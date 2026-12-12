"""docs/nightly-changelog.md: the entries since the last stable release, under
the headings "### Added", "### Changed" and "### Fixed", already worded as the
stable release notes show them. Nightly notes and stable release notes are
both made from it here, so neither has to be rearranged by hand.

  changelog.py --check FILE   fail unless FILE has exactly those sections
"""
import sys
from pathlib import Path

SECTIONS = ("Added", "Changed", "Fixed")
FOOTER = "Plus various smaller improvements and fixes."


def key(entry):
    # An image attached after <br>, bold and colons may change without making
    # the entry new.
    return entry.split("<br>")[0].replace("**", "").replace(":", "").strip()


def problems(text):
    """Why the file is not three sections of "- " entries; empty when it is."""
    found, errors = [], []
    for number, raw in enumerate(text.splitlines(), 1):
        line = raw.strip()
        if not line:
            continue
        if line.startswith("### "):
            name = line[4:].strip()
            if name not in SECTIONS:
                errors.append(f"line {number}: unknown section '{name}', use {', '.join(SECTIONS)}")
            found.append(name)
        elif not line.startswith("- "):
            errors.append(f"line {number}: only '- ' entries belong in the changelog")
        elif not found:
            errors.append(f"line {number}: entry before the first section")
    if found != list(SECTIONS):
        errors.append("sections must be exactly: " + ", ".join(f"### {name}" for name in SECTIONS))
    return errors


def sections(text):
    """Entries per section, in file order. Entries outside a section (files
    written before the sections existed) count as Changed, so they still
    show up and still compare as released."""
    groups = {name: [] for name in SECTIONS}
    current = "Changed"
    for raw in text.splitlines():
        line = raw.strip()
        if line.startswith("### ") and line[4:].strip() in groups:
            current = line[4:].strip()
        elif line.startswith("- ") and line not in groups[current]:
            groups[current].append(line)
    return groups


def keys(text):
    return {key(entry) for entries in sections(text).values() for entry in entries}


def without(text, released):
    """The sections of `text` without the entries `released` already has."""
    old = keys(released)
    return {name: [e for e in entries if key(e) not in old] for name, entries in sections(text).items()}


def render(groups, footer=False):
    """Release notes: "**Added**" and its entries, and so on; empty sections
    are left out. Empty text when there is no entry."""
    parts = ["**" + name + "**\n" + "\n".join(groups[name]) for name in SECTIONS if groups.get(name)]
    if not parts:
        return ""
    return "\n\n".join(parts + ([FOOTER] if footer else []))


def file_text(groups):
    """The changelog file for these entries, with every section present."""
    blocks = []
    for name in SECTIONS:
        entries = groups.get(name) or []
        blocks.append(f"### {name}\n" + "".join(entry + "\n" for entry in entries))
    return "\n".join(blocks)


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "--check":
        errors = problems(Path(sys.argv[2]).read_text(encoding="utf-8"))
        for error in errors:
            print(f"{sys.argv[2]}: {error}")
        if errors:
            return 1
        print(f"{sys.argv[2]}: sections {', '.join(SECTIONS)} in order")
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main())
