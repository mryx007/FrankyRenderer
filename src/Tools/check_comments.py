"""Fail when a new or changed comment runs longer than 8 lines.

Only lines changed since the base (default nightly/main) count, or all with
--all. Third-party code, licence notices and "comment-ok" are exempt.
"""
import argparse
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
MAX_LINES = 8
MARKER = "comment-ok"
CPP = {".cpp", ".h", ".hpp", ".c", ".hlsl"}
HASH = {".py", ".yml", ".yaml"}
THIRD_PARTY = ("src/DirectShow/Include/", "src/DirectShow/external/")
LICENCE = re.compile(r"copyright|\(c\) \d{4}|licen[cs]e|all rights reserved", re.I)


def comment_blocks(text, suffix):
    """(first line, last line, text) of each run of full-line comments, 1-based."""
    blocks, start, lines = [], None, []
    in_block = None  # closing token of an open /* */ or docstring
    in_string = None  # an open triple-quoted string that is not a docstring

    def close(number):
        nonlocal start, lines
        if start is not None:
            blocks.append((start, number - 1, "\n".join(lines)))
        start, lines = None, []

    for number, raw in enumerate(text.splitlines(), 1):
        line = raw.strip()
        if in_string:
            is_comment = False
            if line.count(in_string) % 2:
                in_string = None
        elif in_block:
            is_comment = True
            if in_block in line:
                in_block = None
        elif suffix in CPP and line.startswith("//"):
            is_comment = True
        elif suffix in CPP and line.startswith("/*"):
            is_comment = True
            if "*/" not in line[2:]:
                in_block = "*/"
        elif suffix in HASH and line.startswith("#") and not line.startswith("#!"):
            is_comment = True
        elif suffix == ".py" and line[:3] in ('"""', "'''"):
            is_comment = True
            if line.count(line[:3]) == 1:
                in_block = line[:3]
        else:
            is_comment = False
            if suffix == ".py":
                for quote in ('"""', "'''"):
                    if line.count(quote) % 2:
                        in_string = quote
        if is_comment:
            if start is None:
                start = number
            lines.append(line)
        else:
            close(number)
    close(len(text.splitlines()) + 1)
    return blocks


def changed_lines(base):
    """{path: set of changed line numbers} in the working tree against base."""
    diff = subprocess.run(["git", "diff", "-U0", "--no-color", base, "--"], cwd=ROOT,
                          capture_output=True, text=True, encoding="utf-8", errors="replace")
    if diff.returncode:
        raise RuntimeError(diff.stderr.strip())
    changed, path = {}, None
    for line in diff.stdout.splitlines():
        if line.startswith("+++ "):
            path = None if line == "+++ /dev/null" else line[6:]
        elif line.startswith("@@") and path:
            hunk = re.match(r"@@ -\S+ \+(\d+)(?:,(\d+))? @@", line)
            first, count = int(hunk[1]), int(hunk[2] or 1)
            changed.setdefault(path, set()).update(range(first, first + count))
    return changed


def problems(text, suffix, changed):
    found = []
    for first, last, body in comment_blocks(text, suffix):
        length = last - first + 1
        exempt = MARKER in body or LICENCE.search(body)
        if length > MAX_LINES and not exempt and any(n in changed for n in range(first, last + 1)):
            found.append((first, length))
    return found


def base_ref(requested):
    for ref in ([requested] if requested else ["nightly/main", "@{upstream}"]):
        if subprocess.run(["git", "rev-parse", "--verify", "-q", ref], cwd=ROOT,
                          capture_output=True).returncode == 0:
            return ref
    return None


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--base")
    parser.add_argument("--all", action="store_true")
    args = parser.parse_args()
    if args.all:
        names = subprocess.check_output(["git", "ls-files"], cwd=ROOT, text=True).split("\n")
        files = {name: range(1, 1 << 20) for name in names if name}
    else:
        base = base_ref(args.base)
        if not base:
            print("comment check: no base to compare with, skipped")
            return 0
        files = changed_lines(base)
    failed = 0
    for name, lines in sorted(files.items()):
        path = ROOT / name
        if path.suffix.lower() not in CPP | HASH or name.startswith(THIRD_PARTY) or not path.is_file():
            continue
        text = path.read_text(encoding="utf-8", errors="replace")
        for first, length in problems(text, path.suffix.lower(), lines):
            print(f"{name}:{first}: comment of {length} lines, at most {MAX_LINES}")
            failed += 1
    if failed:
        return 1
    print(f"comment check: {'all' if args.all else 'new'} comments at most {MAX_LINES} lines")
    return 0


if __name__ == "__main__":
    sys.exit(main())
