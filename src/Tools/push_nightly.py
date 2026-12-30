"""Push nightly-main to the Nightly repository: merge what is new there
(Weblate), run every local check unless they passed on this code already,
push. Checks before the commit count: the same code is not checked twice.

  push_nightly.py             check if needed, push
  push_nightly.py --check     only the checks, also before the commit
  push_nightly.py --ci        wait for the GitHub runs of the pushed commit
"""
from concurrent.futures import ThreadPoolExecutor
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
REMOTE = "nightly"
BRANCH = "nightly-main"
REPOSITORY = "mryx007/FrankyRenderer-Nightly"
# What Code checks react to (.github/workflows/checks.yml).
CODE = ["src", ".github", "*requirements*.txt", "*.cmd", ".clang-format"]
PYTHON = sys.executable
# One after the other: each needs the build, and both keep the computer busy
# (the filter tests measure timing, the CI checks use every core).
IN_ORDER = [
    ("build", ["cmd", "/c", str(ROOT / "build.cmd")]),
    ("filter tests", [PYTHON, "src/Tests/run_tests.py"]),
    # Not in the GitHub checks: it needs a real GPU.
    ("light levels", [PYTHON, "-c", "import subprocess as s, sys; sys.exit("
                      "s.call(['cmd', '/c', r'src\\Tests\\build_light_levels_tests.cmd'])"
                      " or s.call([sys.executable, 'src/Tests/run_tests.py', '--light-levels']))"]),
    ("CI checks", [PYTHON, "src/Tools/run_ci_checks.py"]),
]
# Only read sources, so they run beside the build.
CHANGELOG = ("changelog", [PYTHON, "src/Tools/changelog.py", "--check", "docs/nightly-changelog.md"])
BESIDE_BUILD = [
    ("format", [PYTHON, "src/Tools/format_code.py", "--check"]),
    ("translations", [PYTHON, ".github/scripts/translation_checks.py"]),
    ("Weblate PRs", [PYTHON, ".github/scripts/test_weblate_prs.py"]),
    ("dependency updates", [PYTHON, ".github/scripts/test_dependency_updates.py"]),
    ("nightly notes", [PYTHON, ".github/scripts/test_nightly_notes.py"]),
    CHANGELOG,
    ("spam guard", [PYTHON, ".github/scripts/test_spam_guard.py"]),
    ("comment check", [PYTHON, "src/Tools/test_check_comments.py"]),
    # Not in the GitHub checks: it opens the settings window.
    ("menu test", [PYTHON, "-c", "import subprocess as s, sys; sys.exit("
                   "s.call(['cmd', '/c', r'src\\Tests\\build_direct2d_tests.cmd', 'build'])"
                   " or s.call([sys.executable, 'src/Tests/run_tests.py', '--direct2d-model']))"]),
    ("workflow YAML", [PYTHON, "-c", "import pathlib,yaml; [yaml.safe_load(p.read_text(encoding='utf-8')) "
                                     "for p in pathlib.Path('.github').rglob('*.yml')]"]),
]


def git(*args, env=None):
    result = subprocess.run(
        ["git", "-C", str(ROOT), *args], capture_output=True, text=True, encoding="utf-8", env=env
    )
    if result.returncode:
        sys.exit(f"git {' '.join(args)} failed:\n{result.stderr}")
    return result.stdout.strip()


def committed_code():
    # File names and contents of the committed code, independent of docs.
    return git("ls-tree", "-r", "HEAD", "--", *CODE)


def code_on_disk():
    # The same list for the files as they are now, new ones included, read
    # through a copy of the index: staging stays as it is.
    with tempfile.TemporaryDirectory() as folder:
        index = Path(folder) / "index"
        shutil.copyfile(git("rev-parse", "--path-format=absolute", "--git-path", "index"), index)
        env = dict(os.environ, GIT_INDEX_FILE=str(index))
        git("add", "-A", "--", "src", ".github", ":(glob)*", env=env)
        return git("ls-tree", "-r", git("write-tree", env=env), "--", *CODE)


def stamp():
    # In a worktree .git is a file; ask git for its folder.
    return Path(git("rev-parse", "--absolute-git-dir")) / "franky-checked"


def checked(code):
    return stamp().exists() and stamp().read_text(encoding="utf-8") == code


def run(check):
    name, command = check
    started = time.monotonic()
    result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, errors="replace")
    if result.returncode:
        print(result.stdout[-6000:] + result.stderr[-3000:])
        print(f"FAILED: {name} ({result.returncode})", flush=True)
        return False
    print(f"passed: {name} ({time.monotonic() - started:.0f} s)", flush=True)
    return True


def run_checks():
    code = code_on_disk()
    if checked(code):
        print("Checks already passed on this code.", flush=True)
        return
    started = time.monotonic()
    with ThreadPoolExecutor(max_workers=4) as pool:
        beside = [pool.submit(run, check) for check in BESIDE_BUILD]
        passed = run(IN_ORDER[0])
        passed = all([result.result() for result in beside]) and passed
    if not passed or not all(run(check) for check in IN_ORDER[1:]):
        sys.exit(1)
    if code_on_disk() != code:
        sys.exit("The code changed while the checks ran: run them again.")
    stamp().write_text(code, encoding="utf-8", newline="")
    print(f"All checks passed in {time.monotonic() - started:.0f} s.", flush=True)


def token():
    result = subprocess.run(["git", "credential", "fill"], input="protocol=https\nhost=github.com\n\n",
                            capture_output=True, text=True)
    for line in result.stdout.splitlines():
        if line.startswith("password="):
            return line[9:]
    return ""


def runs(sha, auth):
    request = urllib.request.Request(f"https://api.github.com/repos/{REPOSITORY}/actions/runs?head_sha={sha}")
    if auth:
        request.add_header("Authorization", f"Bearer {auth}")
    try:
        with urllib.request.urlopen(request, timeout=30) as response:
            return json.load(response)["workflow_runs"]
    except OSError:
        return None


def wait_for_ci(sha, touched_code):
    auth = token()
    started = time.monotonic()
    seen = None
    while time.monotonic() - started < 40 * 60:
        found = runs(sha, auth)
        if found:
            seen = seen or time.monotonic()
            # Runs may start a few seconds apart; settle before judging.
            if time.monotonic() - seen > 20 and all(r["status"] == "completed" for r in found):
                failed = False
                for r in found:
                    print(f"{r['name']}: {r['conclusion']}")
                    failed |= r["conclusion"] not in ("success", "skipped")
                return 1 if failed else 0
        elif found is not None and not touched_code and time.monotonic() - started > 45:
            print("No CI runs: the push changed no code.")
            return 0
        time.sleep(15)
    print("CI did not finish within 40 minutes.")
    return 1


def main():
    args = sys.argv[1:]
    if args not in ([], ["--check"], ["--ci"]):
        print(__doc__)
        return 2
    if args == ["--check"]:
        run_checks()
        return 0
    if git("rev-parse", "--abbrev-ref", "HEAD") != BRANCH:
        sys.exit(f"Not on {BRANCH}.")
    git("fetch", "-q", REMOTE)
    remote = f"{REMOTE}/main"
    if args == ["--ci"]:
        touched_code = bool(git("diff", "--name-only", f"{remote}~1..{remote}", "--", *CODE))
        return wait_for_ci(git("rev-parse", remote), touched_code)
    if git("rev-list", "--count", f"HEAD..{remote}") != "0":
        print(f"Merging new commits from {remote}.")
        git("merge", "--no-edit", remote)
    pending = git("rev-list", "--count", f"{remote}..HEAD")
    if pending == "0":
        print("Nothing to push.")
        return 0
    if not checked(committed_code()):
        if code_on_disk() != committed_code():
            sys.exit("The code on disk is not what was committed: commit or remove the rest first.")
        run_checks()
    elif not run(CHANGELOG):  # docs are not part of the remembered code
        return 1
    push = subprocess.run(["git", "-C", str(ROOT), "push", REMOTE, f"{BRANCH}:main"], text=True)
    if push.returncode:
        return push.returncode
    print(f"Pushed {pending} commit(s), {git('rev-parse', '--short', 'HEAD')}.", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
