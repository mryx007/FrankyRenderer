"""GPU checks with AddressSanitizer: run locally before every Nightly push.

The CI has no GPU, so the renderer's playback paths are checked here. The
renderer and the two consistency checks are built with AddressSanitizer into
build/asan (the normal build stays as it is), then test_filter plays every
scenario with that renderer through Tests/run_tests.py, which gives each run
disposable settings. Any use after free or overflow stops the run with the
exact place. Nothing here goes into a package.
"""

import os
from pathlib import Path
import re
import subprocess
import sys
import time

SRC = Path(__file__).resolve().parents[1]
# test_filter scenarios; flush-race needs the GPU path.
SCENARIOS = [
    [],
    ["--gpu"],
    ["--nv12"],
    ["--p016"],
    ["--srv"],
    ["--interlaced"],
    ["--bff"],
    ["--weave"],
    ["--eos"],
    ["--yadif"],
    ["--force-bff"],
    ["--motion"],
    ["--sharpen"],
    ["--startup"],
    ["--mpcbe-owner"],
    ["--focus"],
    ["--mixed-weave"],
    ["--mixed-order"],
    ["--field-duration"],
    ["--frame-step"],
    ["--sparse"],
    ["--hiccup"],
    ["--small-queues"],
    ["--queue-change"],
    ["--profile-key"],
    ["--flush-race", "--gpu"],
]
OTHER_CHECKS = ["--input-consistency", "--output-consistency"]


def build(script, sanitize):
    env = dict(os.environ)
    if sanitize:
        env["FRANKY_SANITIZE"] = "1"
    result = subprocess.run(
        ["cmd", "/c", str(SRC / script)], cwd=SRC, env=env, capture_output=True, text=True, errors="replace"
    )
    if result.returncode:
        print(result.stdout + result.stderr)
        print(f"FAIL build {script}")
    return result.returncode == 0


def run(arguments):
    result = subprocess.run(
        [sys.executable, str(SRC / "Tests" / "run_tests.py"), "--sanitize", *arguments],
        cwd=SRC,
        capture_output=True,
        text=True,
        errors="replace",
    )
    output = result.stdout + result.stderr
    exit_code = re.findall(r"EXIT (0x[0-9a-f]+)", output)
    label = " ".join(arguments) or "default"
    if result.returncode == 0:
        print(f"PASS {label}", flush=True)
        return True
    sanitizer = output.find("ERROR: AddressSanitizer")
    detail = output[sanitizer : sanitizer + 4000] if sanitizer >= 0 else "\n".join(
        line for line in output.splitlines() if line.startswith(("FAIL", "TIMEOUT"))
    )
    print(f"FAIL {label} ({exit_code[-1] if exit_code else result.returncode})\n{detail}", flush=True)
    return False


def main():
    started = time.monotonic()
    if not (
        build("Tools/build.cmd", True)
        and build("Tests/build_tests.cmd", False)
        and build("Tests/build_input_consistency_tests.cmd", True)
        and build("Tests/build_output_consistency_tests.cmd", True)
    ):
        return 1
    print(f"builds: {time.monotonic() - started:.0f} s", flush=True)
    failed = [arguments for arguments in SCENARIOS if not run(arguments)]
    failed += [[check] for check in OTHER_CHECKS if not run([check])]
    seconds = time.monotonic() - started
    total = len(SCENARIOS) + len(OTHER_CHECKS)
    if failed:
        print(f"FAIL sanitized GPU checks: {len(failed)} of {total} in {seconds:.0f} s")
        return 1
    print(f"PASS sanitized GPU checks: {total} runs, no memory errors, in {seconds:.0f} s")
    return 0


if __name__ == "__main__":
    sys.exit(main())
