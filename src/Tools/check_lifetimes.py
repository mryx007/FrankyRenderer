"""Lifetime check: finds pointers and references that outlive what they point to.

clang-tidy with Clang's lifetime analysis runs over the renderer sources and
every header they include, so the whole renderer and its menu are covered, not
only code that a test runs (issue #73: a pointer into a list that was already
freed). Any finding fails the check. Run from anywhere; needs clang-tidy (pip install
clang-tidy) and the Visual Studio C++ tools.
"""

from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

SRC = Path(__file__).resolve().parents[1]
SOURCES = [
    "DolbyVision/Processor.cpp",
    "Renderer/Backend.cpp",
    "Renderer/ColorManagement.cpp",
    "Renderer/PixelLayout.cpp",
    "Renderer/MediaFormat.cpp",
    "Renderer/MediaSampleSideData.cpp",
    "Renderer/SideDataAllocator.cpp",
    "Settings/Settings.cpp",
    "Renderer/Filter.cpp",
    "UI/Direct2DSettingsHost.cpp",
    "UI/Direct2DSettingsPage.cpp",
    "Renderer/dllmain.cpp",
]
CHECKS = ",".join(
    [
        "-*",
        "clang-diagnostic-dangling*",
        "clang-diagnostic-return-stack-address",
        "clang-diagnostic-lifetime-safety*",
        "bugprone-dangling-handle",
        "bugprone-use-after-move",
        "clang-analyzer-cplusplus.InnerPointer",
        "clang-analyzer-cplusplus.NewDelete",
    ]
)
# Clang's lifetime analysis with inference: it works out which results point
# into which arguments, so a pointer into a freed temporary is found without
# marking anything (issue #73). Left out: suggestions to mark functions (the
# inference covers them) and "invalidation", which in Clang 23 flags every
# container that is changed and then used again.
WARNINGS = [
    "-Wdangling",
    "-Wreturn-stack-address",
    "-Wlifetime-safety-all",
    "-Wno-lifetime-safety-suggestions",
    "-Wno-lifetime-safety-intra-tu-suggestions",
    "-Wno-lifetime-safety-intra-tu-constructor-suggestions",
    "-Wno-lifetime-safety-cross-tu-suggestions",
    "-Wno-lifetime-safety-cross-tu-constructor-suggestions",
    "-Wno-lifetime-safety-invalidation",
    "-Xclang",
    "-flifetime-safety-inference",
]
# Only our own headers count: not Windows, the C++ library or dependencies.
OWN_FILES = r".*[\\/]src[\\/](DolbyVision|Renderer|Settings|UI|Tools|Tests)[\\/]"
HEADER_FILTER = OWN_FILES + ".*"


def visual_studio_environment():
    if os.environ.get("VCToolsInstallDir"):
        return dict(os.environ)
    output = subprocess.run(
        ["cmd", "/c", "call", str(SRC / "Tools" / "vsenv.cmd"), ">nul", "&&", "set"],
        capture_output=True,
        text=True,
        errors="replace",
        check=True,
    ).stdout
    return dict(line.split("=", 1) for line in output.splitlines() if "=" in line)


def without_own_sources(env):
    # vsenv.cmd puts src into INCLUDE, which Clang reads as system headers and
    # then leaves out of the analysis: our headers must stay user headers.
    env = dict(env)
    own = os.path.normcase(os.path.normpath(str(SRC)))
    env["INCLUDE"] = ";".join(
        folder
        for folder in env.get("INCLUDE", "").split(";")
        if folder and os.path.normcase(os.path.normpath(folder)) != own
    )
    return env


def check(source, env):
    command = [
        "clang-tidy",
        str(SRC / source),
        f"--checks={CHECKS}",
        f"--header-filter={HEADER_FILTER}",
        "--warnings-as-errors=*",
        "--quiet",
    ]
    command += [f"--extra-arg={warning}" for warning in WARNINGS]
    command += [
        "--",
        "--driver-mode=cl",
        "/std:c++20",
        "/EHsc",
        "/DUNICODE",
        "/D_UNICODE",
        "/D_WIN32_WINNT=0x0A00",
        "/DNOMINMAX",
        f"/I{SRC / 'build' / 'obj'}",
        f"/I{SRC / 'deps' / 'lavffmpeg' / 'include'}",
        f"/I{SRC / 'deps' / 'msys' / 'ucrt64' / 'include'}",
        f"/I{SRC / 'DirectShow' / 'external' / 'BaseClasses'}",
        f"/I{SRC}",
    ]
    result = subprocess.run(command, cwd=SRC, env=env, capture_output=True, text=True, errors="replace")
    return source, result.returncode, result.stdout + result.stderr


def main():
    if not shutil.which("clang-tidy"):
        print("clang-tidy is missing: pip install clang-tidy")
        return 1
    env = without_own_sources(visual_studio_environment())
    with ThreadPoolExecutor(max_workers=os.cpu_count()) as pool:
        results = list(pool.map(lambda source: check(source, env), SOURCES))
    # A header finding shows up once per source that includes it. Findings in
    # other people's headers (DirectShow/Include, deps) are not ours to fix.
    findings = {}
    for source, code, output in results:
        found = 0
        for block in re.split(r"\n(?=.+?:\d+:\d+: (?:warning|error): )", output):
            match = re.match(r"(.+?):(\d+):(\d+): (?:warning|error): ", block)
            if not match:
                continue
            found += 1
            if re.match(OWN_FILES, os.path.normpath(match.group(1))):
                findings.setdefault(match.group(0), block.strip())
        if code and not found:
            print(f"{source}: clang-tidy failed ({code})\n{output}")
            return 1
    for block in findings.values():
        print(block)
    if findings:
        print(f"FAIL lifetime check: {len(findings)} finding(s)")
        return 1
    print(f"PASS lifetime check: {len(SOURCES)} sources and their headers")
    return 0


if __name__ == "__main__":
    sys.exit(main())
