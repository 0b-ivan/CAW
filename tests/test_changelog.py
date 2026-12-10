"""Changelog fragments fold into one new version without touching the history."""
import importlib.machinery
import importlib.util
import json
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
loader = importlib.machinery.SourceFileLoader("changelog_tool", str(ROOT / "bin" / "changelog"))
spec = importlib.util.spec_from_loader("changelog_tool", loader)
changelog = importlib.util.module_from_spec(spec)
loader.exec_module(changelog)

HISTORY = """export const changelog = [
  {
    version: '1.13.0',
    date: '2026-12-10',
    de: [
      'Alt.',
    ],
    en: [
      'Old.',
    ],
  },
  {
    version: '1.10.0',
    date: '2026-12-09',
    de: [
      'Älter.',
    ],
    en: [
      'Older.',
    ],
  },
];

export const currentVersion = changelog[0].version;
"""


class Repo:
    def __init__(self):
        self.root = Path(tempfile.mkdtemp())
        (self.root / "web").mkdir()
        (self.root / "changelog.d").mkdir()
        (self.root / "web" / "changelog.js").write_text(HISTORY, encoding="utf-8")

    def fragment(self, name, data):
        path = self.root / "changelog.d" / name
        path.write_text(json.dumps(data, ensure_ascii=False), encoding="utf-8")
        return path

    def text(self):
        return (self.root / "web" / "changelog.js").read_text(encoding="utf-8")

    def remove(self):
        shutil.rmtree(self.root)


def fragment(kind="fix", de="Behoben.", en="Fixed."):
    return {"type": kind, "de": [de], "en": [en]}


class ReleaseTest(unittest.TestCase):
    def setUp(self):
        self.repo = Repo()
        self.addCleanup(self.repo.remove)

    def test_fix_only_bumps_patch_of_highest_version(self):
        self.repo.fragment("a.json", fragment())
        self.assertEqual(changelog.release(self.repo.root, "2026-12-11"), "1.13.1")
        text = self.repo.text()
        self.assertTrue(text.startswith("export const changelog = [\n  {\n    version: '1.13.1',\n"
                                        "    date: '2026-12-11',\n    de: [\n      'Behoben.',\n"))
        self.assertIn(HISTORY.split("[\n", 1)[1], text)

    def test_any_feat_bumps_minor_and_lists_features_first(self):
        self.repo.fragment("a-fix.json", fragment("fix", "Fix A.", "Fix A."))
        self.repo.fragment("b-feat.json", fragment("feat", "Neu B.", "New B."))
        self.assertEqual(changelog.release(self.repo.root, "2026-12-11"), "1.14.0")
        text = self.repo.text()
        self.assertLess(text.index("Neu B."), text.index("Fix A."))

    def test_release_deletes_fragments_and_keeps_other_files(self):
        self.repo.fragment("a.json", fragment())
        (self.repo.root / "changelog.d" / "README.md").write_text("x", encoding="utf-8")
        changelog.release(self.repo.root, "2026-12-11")
        self.assertEqual([p.name for p in (self.repo.root / "changelog.d").iterdir()], ["README.md"])

    def test_no_fragments_changes_nothing(self):
        self.assertIsNone(changelog.release(self.repo.root, "2026-12-11"))
        self.assertEqual(self.repo.text(), HISTORY)

    def test_quotes_and_backslashes_are_escaped(self):
        self.repo.fragment("a.json", fragment(de="Karte „Hallo“ und Ivan's \\ Test"))
        changelog.release(self.repo.root, "2026-12-11")
        self.assertIn("'Karte „Hallo“ und Ivan\\'s \\\\ Test',", self.repo.text())

    def test_invalid_fragment_stops_the_release_without_changes(self):
        self.repo.fragment("a.json", fragment())
        self.repo.fragment("b.json", {"type": "chore", "de": ["x"], "en": ["x"]})
        with self.assertRaises(changelog.FragmentError):
            changelog.release(self.repo.root, "2026-12-11")
        self.assertEqual(self.repo.text(), HISTORY)
        self.assertTrue((self.repo.root / "changelog.d" / "a.json").exists())

    def test_generated_file_is_valid_javascript(self):
        if not shutil.which("node"):
            self.skipTest("node not installed")
        self.repo.fragment("a.json", fragment("feat", "Ein 'Zitat'.", "A \\ quote."))
        changelog.release(self.repo.root, "2026-12-11")
        script = ("import(process.argv[1]).then(m => { if (m.currentVersion !== '1.14.0') process.exit(1); })")
        subprocess.run(["node", "--input-type=module", "-e", script,
                        (self.repo.root / "web" / "changelog.js").as_uri()], check=True)


class FragmentValidationTest(unittest.TestCase):
    def setUp(self):
        self.repo = Repo()
        self.addCleanup(self.repo.remove)

    def errors_for(self, data):
        path = self.repo.fragment("x.json", data)
        try:
            changelog.load_fragment(path)
        except changelog.FragmentError as error:
            return str(error)
        return None

    def test_valid_fragment(self):
        self.assertIsNone(self.errors_for(fragment()))

    def test_rejects_version_and_unknown_keys(self):
        self.assertIsNotNone(self.errors_for({**fragment(), "version": "1.2.0"}))

    def test_rejects_unknown_type(self):
        self.assertIsNotNone(self.errors_for(fragment(kind="docs")))

    def test_rejects_missing_translation(self):
        self.assertIsNotNone(self.errors_for({"type": "fix", "de": ["Nur Deutsch."], "en": []}))
        self.assertIsNotNone(self.errors_for({"type": "fix", "de": ["A.", "B."], "en": ["A."]}))

    def test_rejects_multiline_text(self):
        self.assertIsNotNone(self.errors_for(fragment(de="Zwei\nZeilen")))


class BranchCheckTest(unittest.TestCase):
    def setUp(self):
        self.repo = Repo()
        self.addCleanup(self.repo.remove)
        self.git("init", "-q", "-b", "main")
        self.git("add", ".")
        self.git("commit", "-q", "-m", "base")
        self.git("checkout", "-q", "-b", "topic")

    def git(self, *args):
        subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@example.invalid", *args],
                       cwd=self.repo.root, check=True, capture_output=True)

    def commit(self):
        self.git("add", "-A")
        self.git("commit", "-q", "-m", "change")

    def test_branch_without_fragment_fails(self):
        (self.repo.root / "web" / "other.js").write_text("x", encoding="utf-8")
        self.commit()
        errors = changelog.check(self.repo.root, "main")
        self.assertEqual(len(errors), 1)
        self.assertIn("No changelog fragment", errors[0])

    def test_branch_with_fragment_passes(self):
        self.repo.fragment("topic.json", fragment())
        self.commit()
        self.assertEqual(changelog.check(self.repo.root, "main"), [])

    def test_branch_editing_changelog_js_fails(self):
        self.repo.fragment("topic.json", fragment())
        (self.repo.root / "web" / "changelog.js").write_text(HISTORY + "\n", encoding="utf-8")
        self.commit()
        errors = changelog.check(self.repo.root, "main")
        self.assertTrue(any("release workflow" in error for error in errors))


if __name__ == "__main__":
    unittest.main()
