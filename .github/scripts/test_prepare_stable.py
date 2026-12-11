"""Exercise stable promotion with divergent branches, without GitHub or a renderer build."""
import json
from pathlib import Path
import subprocess
import tempfile
import types
import unittest

import prepare_stable


class StablePromotionTest(unittest.TestCase):
    def test_requested_version(self):
        self.assertEqual(prepare_stable.release_version("1.1"), "1.1.1")
        self.assertEqual(prepare_stable.release_version("1.1", "1.2"), "1.2")
        self.assertEqual(prepare_stable.release_version("1.1", "2.0"), "2.0")
        for older in ("1.1", "1.0.9"):
            with self.assertRaisesRegex(ValueError, "newer"):
                prepare_stable.release_version("1.1", older)
        with self.assertRaises(ValueError):
            prepare_stable.release_version("1.1", "v1.2")

    def test_sectioned_notes(self):
        # src/Tools/changelog.py arrives with the first Nightly that uses sections.
        path = prepare_stable.ROOT / "src/Tools/changelog.py"
        if not path.is_file():
            self.skipTest("no sectioned changelog yet")
        changelog = types.ModuleType("changelog")
        exec(compile(path.read_text(encoding="utf-8"), "changelog.py", "exec"), changelog.__dict__)
        previous = "### Added\n\n### Changed\n\n### Fixed\n- Old crash.\n"
        current = "### Added\n- New thing.\n\n### Changed\n\n### Fixed\n- Old crash.\n- New crash.\n"
        self.assertEqual(prepare_stable.stable_notes(current, previous, changelog),
                         "**Added**\n- New thing.\n\n**Fixed**\n- New crash.\n\n" + changelog.FOOTER)
        # The Nightly released before the sections had a plain list.
        self.assertEqual(prepare_stable.stable_notes(current, "- Old crash.\n", changelog),
                         "**Added**\n- New thing.\n\n**Fixed**\n- New crash.\n\n" + changelog.FOOTER)
        with self.assertRaisesRegex(ValueError, "No new changelog entries"):
            prepare_stable.stable_notes(current, current, changelog)

    def test_exact_nightly_tree_with_stable_docs_and_release_notice(self):
        with tempfile.TemporaryDirectory(prefix="promotion-test-") as directory:
            root = Path(directory)

            def git(*args):
                return subprocess.check_output(["git", *args], cwd=root, text=True,
                                               encoding="utf-8", stderr=subprocess.STDOUT).strip()

            def write(name, text):
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(text, encoding="utf-8")

            git("init", "--initial-branch=main")
            git("config", "user.name", "Promotion test")
            git("config", "user.email", "test@example.invalid")
            write("README.md", "base overview")
            for name in ("automation.md", "nightly-builds.md", "build.md"):
                write("docs/" + name, "base docs")
            write(".github/workflows/build.yml", "base CI")
            write("docs/screenshots/general.png", "base screenshot")
            write("docs/nightly-changelog.md", "- Fixed the first issue.\n")
            write("src/Renderer/Feature.cpp", "base implementation")
            write("src/Renderer/Renderer.rc", 'FILEVERSION 1,0,9,0\nPRODUCTVERSION 1,0,9,0\n'
                  'VALUE "FileVersion", "1.0.9"\nVALUE "ProductVersion", "1.0.9"\n')
            write("src/Tools/package.py", 'shutil.copy2(ROOT / "Tools/INSTALL.txt", out / "INSTALL.txt")\n')
            write("src/Tools/package_variants.py", "obsolete packager")
            git("add", ".")
            git("commit", "-m", "Base")
            git("switch", "-c", "nightly")
            write("src/Renderer/Feature.cpp", "tested Nightly implementation")
            write("README.md", "short Nightly overview")
            write(".github/workflows/build.yml", "Nightly CI")
            write("docs/screenshots/general.png", "old Nightly screenshot")
            write("docs/screenshots/menu/1.png", "Nightly changelog image")
            write("docs/nightly-changelog.md", "- Fixed the first issue.\n- Fixed the second issue.\n")
            (root / "src/Tools/package_variants.py").unlink()
            write("src/Tools/package_release.py", 'version = "nightly-" + build_id if channel == "nightly" else "1.0.9"\n')
            git("add", "-A")
            git("commit", "-m", "Tested Nightly")
            nightly = git("rev-parse", "HEAD")
            git("switch", "main")
            write("src/Renderer/Feature.cpp", "divergent stable implementation")
            write("README.md", "full stable overview")
            write(".github/workflows/build.yml", "stable publication CI")
            write("docs/screenshots/general.png", "stable screenshot")
            write("docs/screenshots/profiles.png", "stable-only screenshot")
            write(".github/release-notices/1.1.md", "## Important upgrade information\n\nOne package for both players.\n")
            git("add", ".")
            git("commit", "-m", "Divergent stable changes")
            stable = git("rev-parse", "HEAD")

            original_root = prepare_stable.ROOT
            prepare_stable.ROOT = root
            try:
                plan = prepare_stable.prepare("1.0.9", nightly, root / "promotion")
                self.assertEqual(plan["version"], "1.1")
                self.assertEqual(plan["base_commit"], stable)
                self.assertEqual(git("show", "HEAD:src/Renderer/Feature.cpp"), "tested Nightly implementation")
                self.assertEqual(git("show", "HEAD:README.md"), "full stable overview")
                self.assertEqual(git("show", "HEAD:.github/workflows/build.yml"), "stable publication CI")
                self.assertEqual(git("show", "HEAD:docs/screenshots/general.png"), "stable screenshot")
                self.assertEqual(git("show", "HEAD:docs/screenshots/profiles.png"), "stable-only screenshot")
                self.assertNotIn("docs/screenshots/menu/1.png", git("ls-tree", "-r", "--name-only", "HEAD").splitlines())
                self.assertFalse((root / "src/Tools/package_variants.py").exists())
                changed = git("diff", "--name-only", nightly, "HEAD", "--", "src").splitlines()
                self.assertEqual(set(changed), {"src/Renderer/Renderer.rc", "src/Tools/package_release.py"})
                self.assertEqual(git("show", "-s", "--format=%P", "HEAD").split(), [stable, nightly])
                notes = (root / "promotion/release-notes.md").read_text(encoding="utf-8")
                self.assertTrue(notes.startswith("## Important upgrade information"))
                self.assertIn("## Changes\n\n- Fixed the first issue.\n- Fixed the second issue.", notes)
                self.assertEqual(json.loads((root / ".github/last-promoted-nightly.json").read_text())["source_commit"], nightly)
                with self.assertRaisesRegex(ValueError, "already been published"):
                    prepare_stable.prepare("1.1", nightly, root / "second-promotion")
            finally:
                prepare_stable.ROOT = original_root


if __name__ == "__main__":
    unittest.main()
