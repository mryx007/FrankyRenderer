"""Pre-push check: a language that was complete once must stay complete.

Reads the lines Git gives a pre-push hook from stdin. For every push to main:
  - the template must hold every menu text of the source, and
  - each language that was ever fully translated must have all of them.
A language counts from the first commit in which it was complete, so a new one
is checked without being listed anywhere.

  check_push_translations.py --install   set up the hook for this clone
"""
import subprocess
import sys
import tempfile
from pathlib import Path

import translations

ROOT = Path(__file__).resolve().parents[2]
TEMPLATE = "translations/FrankyRenderer.pot"
MENU_SOURCES = ("src/UI", "src/Settings", "src/Renderer", "src/Tools/menu_texts.cpp")
# The user's own hooks run first; this clone's folder replaces theirs.
OWN = '#!/bin/sh\n# Set up by src/Tools/check_push_translations.py --install.\nown="$(git config --global --path core.hooksPath)/%s"\n'
COMMIT_MSG = OWN % "commit-msg" + '[ -x "$own" ] || exit 0\nexec "$own" "$@"\n'
PRE_PUSH = OWN % "pre-push" + """input=$(cat)
if [ -x "$own" ]; then
  printf '%s\\n' "$input" | "$own" "$@" || exit 1
fi
"""


def git(*args):
    return subprocess.run(["git", "-C", str(ROOT), *args], capture_output=True, check=True).stdout


def blobs(commit):
    """Object id per file in translations/ at that commit."""
    found = {}
    for line in git("ls-tree", "-r", commit, "--", "translations").decode().splitlines():
        info, path = line.split("\t", 1)
        found[path] = info.split()[2]
    return found


class Catalogs:
    """Texts of template and translation files, each version read once."""

    def __init__(self):
        self.read = {}
        self.git = subprocess.Popen(
            ["git", "-C", str(ROOT), "cat-file", "--batch"], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def close(self):
        self.git.stdin.close()
        self.git.stdout.close()
        self.git.wait()

    def blob(self, name):
        self.git.stdin.write(name.encode() + b"\n")
        self.git.stdin.flush()
        data = self.git.stdout.read(int(self.git.stdout.readline().split()[2]) + 1)
        return data[:-1].decode("utf-8-sig")

    def texts(self, blob, usable):
        if (blob, usable) not in self.read:
            entries = translations.parse_po(self.blob(blob))
            self.read[blob, usable] = {text for text, _, good in entries if good or not usable}
        return self.read[blob, usable]

    def missing(self, files, path):
        return self.texts(files[TEMPLATE], False) - self.texts(files[path], True)


def incomplete(commit):
    """{language: missing texts} for the languages that were complete before."""
    catalogs, now = Catalogs(), blobs(commit)
    missing = {path: catalogs.missing(now, path) for path in now if path.endswith(".po")}
    open_ones = {path for path, texts in missing.items() if texts}
    result = {}
    for old in git("rev-list", commit, "--", "translations").decode().split() if open_ones else ():
        files = blobs(old)
        if TEMPLATE not in files:
            continue
        for path in sorted(open_ones & set(files)):
            if not catalogs.missing(files, path):
                result[Path(path).stem] = missing[path]
                open_ones.discard(path)
        if not open_ones:
            break
    catalogs.close()
    return result


def forgotten(commit, remote):
    """Menu texts of the source that the template lacks. Needs the pushed
    state checked out; building the list takes a while, so only when sources
    of the menu changed."""
    base = [] if set(remote) == {"0"} else [remote]
    if base and not git("diff", "--name-only", remote, commit, "--", *MENU_SOURCES).strip():
        return set()
    if git("rev-parse", "HEAD").decode().strip() != commit or git("status", "--porcelain", "-uno").strip():
        print("Translations: other state checked out, template not compared with the source.")
        return set()
    with tempfile.TemporaryDirectory() as folder:
        fresh = Path(folder) / "menu.pot"
        translations.write_template(fresh)
        texts = {text for text, _, _ in translations.read_po(fresh)}
    stored = translations.parse_po(git("show", f"{commit}:{TEMPLATE}").decode("utf-8-sig"))
    return texts - {text for text, _, _ in stored}


def check(lines):
    failed = False
    for line in lines:
        _, commit, target, remote = line.split()
        if target != "refs/heads/main" or set(commit) == {"0"} or TEMPLATE not in blobs(commit):
            continue
        texts = forgotten(commit, remote)
        if texts:
            failed = True
            print("Not in the template, run src/Tools/translations.py template:")
            print("".join(f"  {text}\n" for text in sorted(texts)), end="")
        for language, missing in incomplete(commit).items():
            failed = True
            print(f"{language}.po was complete, now {len(missing)} texts are missing:")
            print("".join(f"  {text}\n" for text in sorted(missing)), end="")
    if failed:
        print("Push stopped: a Nightly would leave these languages out.")
    return 1 if failed else 0


def install():
    folder = Path(git("rev-parse", "--path-format=absolute", "--git-common-dir").decode().strip()) / "franky-hooks"
    folder.mkdir(exist_ok=True)
    script = Path(__file__).resolve()
    run = (
        f'script="$(git rev-parse --show-toplevel)/{script.relative_to(ROOT).as_posix()}"\n'
        f'[ -f "$script" ] || script="{script.as_posix()}"\n'
        f"printf '%s\\n' \"$input\" | PYTHONUTF8=1 \"{Path(sys.executable).as_posix()}\" \"$script\" >&2\n"
    )
    for name, text in (("pre-push", PRE_PUSH + run), ("commit-msg", COMMIT_MSG)):
        (folder / name).write_text(text, encoding="utf-8", newline="\n")
    git("config", "--local", "core.hooksPath", folder.as_posix())
    print(f"Hooks of this clone: {folder}")
    return 0


if __name__ == "__main__":
    if sys.argv[1:] == ["--install"]:
        sys.exit(install())
    sys.exit(check([line for line in sys.stdin.read().splitlines() if line.strip()]))
