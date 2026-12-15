"""Nightly notes list only entries that are new since the previous build,
grouped like the stable release notes."""
from pathlib import Path
import sys
import unittest

import nightly_notes

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "src" / "Tools"))
import changelog  # noqa: E402

EMPTY = "### Added\n\n### Changed\n\n### Fixed\n"


class NightlyNotesTest(unittest.TestCase):
    def test_new_entries_only(self):
        previous = "### Added\n- Added two.<br><img src=a>\n\n### Changed\n\n### Fixed\n- Fixed one.\n"
        current = ("### Added\n- Added two.<br><img src=b>\n- Added four.\n\n### Changed\n\n"
                   "### Fixed\n- Fixed one.\n- Fixed three.\n")
        self.assertEqual(nightly_notes.new_entries(current, previous),
                         "**Added**\n- Added four.\n\n**Fixed**\n- Fixed three.")
        self.assertEqual(nightly_notes.new_entries(current, current), "")

    def test_lines_added_to_previous_notes(self):
        # A line written into the previous release notes by hand is not new.
        previous = "### Added\n\n### Changed\n\n### Fixed\n- Fixed one.\n"
        body = "Build **1**.\n\n**Fixed**\n- Fixed late.\n\n[Report results](x) with the build ID."
        current = "### Added\n\n### Changed\n\n### Fixed\n- Fixed one.\n- Fixed late.\n- Fixed new.\n"
        self.assertEqual(nightly_notes.new_entries(current, previous + "\n" + body), "**Fixed**\n- Fixed new.")

    def test_bold_is_no_change(self):
        previous = "### Added\n- **Topic:** does this.\n\n### Changed\n\n### Fixed\n- **Some videos:** no longer fail\n"
        current = "### Added\n- Topic: does this.\n\n### Changed\n\n### Fixed\n- Some videos no longer fail\n- New.\n"
        self.assertEqual(nightly_notes.new_entries(current, previous), "**Fixed**\n- New.")

    def test_previous_without_sections(self):
        # The Nightly before the sections existed: its entries are not new.
        current = "### Added\n\n### Changed\n- Old one.\n\n### Fixed\n- New one.\n"
        self.assertEqual(nightly_notes.new_entries(current, "- Old one.\n"), "**Fixed**\n- New one.")

    def test_unreleased_entries_stay(self):
        released = "### Added\n- Added two.<br><img src=a>\n\n### Changed\n\n### Fixed\n- Fixed one.\n"
        current = ("### Added\n- Added two.<br><img src=b>\n- Added four.\n\n### Changed\n\n"
                   "### Fixed\n- Fixed one.\n- Fixed three.\n")
        self.assertEqual(nightly_notes.unreleased(current, released),
                         "### Added\n- Added four.\n\n### Changed\n\n### Fixed\n- Fixed three.\n")
        self.assertEqual(nightly_notes.unreleased(released, released), EMPTY)
        self.assertEqual(nightly_notes.unreleased(EMPTY, ""), EMPTY)

    def test_stable_notes(self):
        text = "### Added\n- New.\n\n### Changed\n\n### Fixed\n- Crash.\n"
        self.assertEqual(changelog.render(changelog.without(text, ""), footer=True),
                         "**Added**\n- New.\n\n**Fixed**\n- Crash.\n\n" + changelog.FOOTER)
        self.assertEqual(changelog.render(changelog.without(text, text), footer=True), "")

    def test_check(self):
        self.assertEqual(changelog.problems(EMPTY), [])
        self.assertEqual(changelog.problems("### Added\n- A.\n### Changed\n### Fixed\n- B.\n"), [])
        self.assertTrue(changelog.problems("- Outside.\n" + EMPTY))
        self.assertTrue(changelog.problems("### Added\n### Fixed\n### Changed\n"))
        self.assertTrue(changelog.problems("### Added\n### Changed\n### Fixed\n### Removed\n"))
        self.assertTrue(changelog.problems(EMPTY + "Some prose.\n"))
        self.assertTrue(changelog.problems(""))

    def test_stable_marker(self):
        sha = "38646bc7e5" + "0" * 30
        self.assertEqual(nightly_notes.promoted_commit('{"source_commit": "%s", "version": "1.2"}' % sha), sha)
        self.assertIsNone(nightly_notes.promoted_commit('{"version": "1.2"}'))
        self.assertIsNone(nightly_notes.promoted_commit('{"source_commit": "main"}'))


if __name__ == "__main__":
    unittest.main()
