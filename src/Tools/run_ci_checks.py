"""Build the non-GPU checks in parallel with AddressSanitizer, then run them
one by one (no interleaved output, no shared settings). The lifetime check
runs alongside the builds. Locally test_settings_ini goes through
run_tests.py, which gives it disposable settings.
"""

from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import subprocess
import sys
import shutil
import time

import check_lifetimes

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "src"
TESTS = SRC / "Tests"
# Each check with the folder its build script runs it from.
CHECKS = [
    ("motion_timing", SRC),
    ("presentation_timing", SRC),
    ("settings_ini", ROOT),
    ("settings_before_playback", SRC),
    ("settings_store", ROOT),
    ("dovi_mapping", SRC),
    ("dv_status", SRC),
    ("field_order", SRC),
    ("film_cadence", SRC),
    ("content_profiles", ROOT),
    ("stream_info", SRC),
    ("load_meter", SRC),
    ("packet_ahead", SRC),
]


def build(name):
    env = dict(os.environ, FRANKY_TEST_BUILD_ONLY="1")
    started = time.monotonic()
    result = subprocess.run(
        ["cmd", "/c", str(TESTS / f"build_{name}_tests.cmd")],
        env=env,
        capture_output=True,
        text=True,
        errors="replace",
    )
    return name, result.returncode, result.stdout + result.stderr, time.monotonic() - started


def lifetimes():
    started = time.monotonic()
    result = subprocess.run(
        [sys.executable, str(SRC / "Tools" / "check_lifetimes.py")],
        capture_output=True,
        text=True,
        errors="replace",
    )
    return "lifetime check", result.returncode, result.stdout + result.stderr, time.monotonic() - started


def copy_sanitizer_runtime():
    # Once for all checks, so they also start outside the Visual Studio shell.
    tools = check_lifetimes.visual_studio_environment().get("VCToolsInstallDir", "")
    runtime = Path(tools) / "bin" / "Hostx64" / "x64" / "clang_rt.asan_dynamic-x86_64.dll"
    shutil.copy2(runtime, SRC / "build" / "bin")


def main():
    in_ci = os.environ.get("GITHUB_ACTIONS") == "true"
    started = time.monotonic()
    # Comments longer than 8 lines fail before anything is built.
    if subprocess.run([sys.executable, str(SRC / "Tools" / "check_comments.py"), "--all"]).returncode:
        return 1
    with ThreadPoolExecutor(max_workers=len(CHECKS) + 1) as pool:
        checked = pool.submit(lifetimes)
        builds = list(pool.map(build, [name for name, _ in CHECKS]))
        builds.append(checked.result())
    failed = False
    for name, code, output, seconds in builds:
        label = name if name == "lifetime check" else f"build {name}"
        print(f"{label}: {seconds:.1f} s{'' if code == 0 else f', FAILED ({code})'}")
        if code:
            print(output)
            failed = True
    print(f"builds together: {time.monotonic() - started:.1f} s", flush=True)
    if failed:
        return 1
    copy_sanitizer_runtime()
    for name, folder in CHECKS:
        if name == "settings_ini" and not in_ci:
            command = [sys.executable, str(TESTS / "run_tests.py"), "--settings-ini"]
        else:
            command = [str(SRC / "build" / "bin" / f"test_{name}.exe")]
        print(f"== test_{name}", flush=True)
        code = subprocess.run(command, cwd=folder).returncode
        if code:
            print(f"FAIL test_{name} ({code})")
            return 1
    print(f"lifetime check and all {len(CHECKS)} checks passed in {time.monotonic() - started:.1f} s")
    return 0


if __name__ == "__main__":
    sys.exit(main())
