"""Push nightly-main to the Nightly repository: merge what is new there
(Weblate), run every local check unless they passed on this code already,
push, then wait for the GitHub runs of the pushed commit (none for docs).

  push_nightly.py             check, push, wait for CI
  push_nightly.py --check     only the checks (and remember them)
  push_nightly.py --no-wait   do not wait for CI
"""
import hashlib
import json
import subprocess
import sys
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
CHECKS = [
    ("build", ["cmd", "/c", str(ROOT / "build.cmd")]),
    ("format", [PYTHON, "src/Tools/format_code.py", "--check"]),
    ("CI checks", [PYTHON, "src/Tools/run_ci_checks.py"]),
    ("filter tests", [PYTHON, "src/Tests/run_tests.py"]),
    ("translations", [PYTHON, ".github/scripts/translation_checks.py"]),
    ("Weblate PRs", [PYTHON, ".github/scripts/test_weblate_prs.py"]),
    ("dependency updates", [PYTHON, ".github/scripts/test_dependency_updates.py"]),
    ("nightly notes", [PYTHON, ".github/scripts/test_nightly_notes.py"]),
    ("changelog", [PYTHON, "src/Tools/changelog.py", "--check", "docs/nightly-changelog.md"]),
    ("spam guard", [PYTHON, ".github/scripts/test_spam_guard.py"]),
    ("comment check", [PYTHON, "src/Tools/test_check_comments.py"]),
    ("workflow YAML", [PYTHON, "-c", "import pathlib,yaml; [yaml.safe_load(p.read_text(encoding='utf-8')) "
                                     "for p in pathlib.Path('.github').rglob('*.yml')]"]),
]


def git(*args, check=True):
    result = subprocess.run(["git", "-C", str(ROOT), *args], capture_output=True, text=True, encoding="utf-8")
    if check and result.returncode:
        sys.exit(f"git {' '.join(args)} failed:\n{result.stderr}")
    return result.stdout.strip()


def code_key():
    # The committed code, independent of docs.
    return hashlib.sha1(git("ls-tree", "-r", "HEAD", "--", *CODE).encode()).hexdigest()


def stamp():
    # In a worktree .git is a file; ask git for its folder.
    return Path(git("rev-parse", "--absolute-git-dir")) / "franky-checked"


def checked():
    return stamp().exists() and stamp().read_text().strip() == code_key()


def run_checks():
    if git("status", "--porcelain", "--untracked-files=no", "--", *CODE):
        sys.exit("Uncommitted code changes: commit them first, the checks test the commit.")
    if checked():
        print("Checks already passed on this code.")
        return
    started = time.monotonic()
    for name, command in CHECKS:
        print(f"== {name}", flush=True)
        at = time.monotonic()
        result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, errors="replace")
        if result.returncode:
            print(result.stdout[-6000:] + result.stderr[-3000:])
            sys.exit(f"FAILED: {name} ({result.returncode})")
        print(f"   passed in {time.monotonic() - at:.0f} s", flush=True)
    stamp().write_text(code_key())
    print(f"All checks passed in {time.monotonic() - started:.0f} s.")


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
    args = set(sys.argv[1:])
    if args - {"--check", "--no-wait"}:
        print(__doc__)
        return 2
    if "--check" in args:
        run_checks()
        return 0
    if git("rev-parse", "--abbrev-ref", "HEAD") != BRANCH:
        sys.exit(f"Not on {BRANCH}.")
    git("fetch", "-q", REMOTE)
    remote = f"{REMOTE}/main"
    if git("rev-list", "--count", f"HEAD..{remote}") != "0":
        print(f"Merging new commits from {remote}.")
        git("merge", "--no-edit", remote)
    run_checks()
    pending = git("rev-list", "--count", f"{remote}..HEAD")
    if pending == "0":
        print("Nothing to push.")
        return 0
    touched_code = bool(git("diff", "--name-only", f"{remote}..HEAD", "--", *CODE))
    push = subprocess.run(["git", "-C", str(ROOT), "push", REMOTE, f"{BRANCH}:main"], text=True)
    if push.returncode:
        return push.returncode
    sha = git("rev-parse", "HEAD")
    print(f"Pushed {pending} commit(s), {sha[:7]}.", flush=True)
    if "--no-wait" in args:
        return 0
    return wait_for_ci(sha, touched_code)


if __name__ == "__main__":
    sys.exit(main())
