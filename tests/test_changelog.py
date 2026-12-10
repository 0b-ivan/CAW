"""Changelog fragments get their version from git tags, after the merge, never twice."""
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

HISTORY = """const history = [
  {
    version: '1.13.0',
    date: '2026-12-10',
    de: ['Alt.'],
    en: ['Old.'],
  },
  {
    version: '1.10.0',
    date: '2026-12-09',
    de: ['Älter.'],
    en: ['Older.'],
  },
];
"""


def fragment(kind="fix", de="Behoben.", en="Fixed."):
    return {"type": kind, "de": [de], "en": [en]}


class Repo:
    """A throwaway git repository shaped like CAW's main branch."""

    def __init__(self):
        self.root = Path(tempfile.mkdtemp())
        (self.root / "web").mkdir()
        (self.root / "changelog.d").mkdir()
        (self.root / "web" / "changelog.js").write_text(HISTORY, encoding="utf-8")
        (self.root / "changelog.d" / "README.md").write_text("x", encoding="utf-8")
        self.git("init", "-q", "-b", "main")
        self.commit("history")

    def git(self, *args):
        return subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@example.invalid", *args],
                              cwd=self.root, check=True, capture_output=True, text=True).stdout

    def write(self, name, data):
        path = self.root / "changelog.d" / name
        path.write_text(data if isinstance(data, str) else json.dumps(data, ensure_ascii=False),
                        encoding="utf-8")

    def commit(self, message="change"):
        self.git("add", "-A")
        self.git("commit", "-q", "--allow-empty", "-m", message)

    def merge(self, **fragments):
        """One squash-merged PR that adds the given fragments."""
        for name, data in fragments.items():
            self.write(f"{name}.json", data)
        self.commit()

    def remove(self):
        shutil.rmtree(self.root)


class TagTest(unittest.TestCase):
    def setUp(self):
        self.repo = Repo()
        self.addCleanup(self.repo.remove)

    def test_every_merge_with_fragments_gets_its_own_version(self):
        self.repo.merge(a=fragment("fix"))
        self.repo.commit("ci only, no fragment")
        self.repo.merge(b=fragment("feat"), c=fragment("fix"))
        self.repo.merge(d=fragment("fix"))
        self.assertEqual(changelog.tag(self.repo.root),
                         ["changelog-1.13.1", "changelog-1.14.0", "changelog-1.14.1"])

    def test_tags_are_never_moved_or_given_twice(self):
        self.repo.merge(a=fragment("feat"))
        self.assertEqual(changelog.tag(self.repo.root), ["changelog-1.14.0"])
        self.assertEqual(changelog.tag(self.repo.root), [])
        self.repo.merge(b=fragment("fix"))
        self.assertEqual(changelog.tag(self.repo.root), ["changelog-1.14.1"])

    def test_later_edit_of_a_fragment_creates_no_version(self):
        self.repo.merge(a=fragment("fix"))
        changelog.tag(self.repo.root)
        self.repo.merge(a=fragment("feat", "Korrigiert.", "Corrected."))
        self.assertEqual(changelog.tag(self.repo.root), [])

    def test_invalid_fragment_does_not_block_later_versions(self):
        self.repo.merge(a="{kaputt")
        self.repo.merge(b=fragment("feat"))
        self.assertEqual(changelog.tag(self.repo.root), ["changelog-1.13.1", "changelog-1.14.0"])


class BuildTest(unittest.TestCase):
    def setUp(self):
        self.repo = Repo()
        self.addCleanup(self.repo.remove)

    def test_releases_newest_first_with_features_before_fixes(self):
        self.repo.merge(a=fragment("fix", "Fix A.", "Fix A."))
        self.repo.merge(b=fragment("fix", "Fix B.", "Fix B."), c=fragment("feat", "Neu C.", "New C."))
        changelog.tag(self.repo.root)
        entries = changelog.build(self.repo.root)
        self.assertEqual([entry["version"] for entry in entries], ["1.14.0", "1.13.1"])
        self.assertEqual(entries[0]["de"], ["Neu C.", "Fix B."])
        self.assertEqual(entries[1]["en"], ["Fix A."])
        self.assertRegex(entries[0]["date"], r"^\d{4}-\d{2}-\d{2}$")

    def test_untagged_fragments_are_not_shown(self):
        self.repo.merge(a=fragment())
        self.assertEqual(changelog.build(self.repo.root), [])

    def test_fixed_typo_in_head_wins(self):
        self.repo.merge(a=fragment(de="Tippfeler."))
        changelog.tag(self.repo.root)
        self.repo.merge(a=fragment(de="Tippfehler."))
        self.assertEqual(changelog.build(self.repo.root)[0]["de"], ["Tippfehler."])

    def test_rollback_shows_only_tags_in_head(self):
        self.repo.merge(a=fragment())
        changelog.tag(self.repo.root)
        self.repo.git("reset", "-q", "--hard", "HEAD~1")
        self.assertEqual(changelog.build(self.repo.root), [])

    def test_written_file_loads_in_the_page_script(self):
        if not shutil.which("node"):
            self.skipTest("node not installed")
        self.repo.merge(a=fragment("feat", "Ein 'Zitat' „hier“.", "A \\ quote."))
        changelog.tag(self.repo.root)
        changelog.write_releases(self.repo.root)
        web = self.repo.root / "web"
        shutil.copy(ROOT / "web" / "changelog.js", web / "changelog.js")
        script = """
          const file = process.argv[1];
          globalThis.fetch = async () => ({ ok: true, json: async () =>
            JSON.parse(require('fs').readFileSync(file, 'utf8')) });
          import(process.argv[2]).then(async (m) => {
            const list = await m.loadChangelog();
            if (list[0].version !== '1.14.0' || list[0].de[0] !== "Ein 'Zitat' „hier“.") process.exit(1);
            if (list[1].version !== m.historyVersion) process.exit(2);
          });
        """
        subprocess.run(["node", "-e", script, str(web / "changelog-releases.json"),
                        (web / "changelog.js").as_uri()], check=True)


class FragmentValidationTest(unittest.TestCase):
    def error_for(self, data):
        try:
            changelog.parse_fragment("x.json", json.dumps(data))
        except changelog.FragmentError as error:
            return str(error)
        return None

    def test_valid_fragment(self):
        self.assertIsNone(self.error_for(fragment()))

    def test_rejects_version_and_unknown_keys(self):
        self.assertIsNotNone(self.error_for({**fragment(), "version": "1.2.0"}))

    def test_rejects_unknown_type(self):
        self.assertIsNotNone(self.error_for(fragment(kind="docs")))

    def test_rejects_missing_translation(self):
        self.assertIsNotNone(self.error_for({"type": "fix", "de": ["Nur Deutsch."], "en": []}))
        self.assertIsNotNone(self.error_for({"type": "fix", "de": ["A.", "B."], "en": ["A."]}))

    def test_rejects_multiline_text(self):
        self.assertIsNotNone(self.error_for(fragment(de="Zwei\nZeilen")))


class BranchCheckTest(unittest.TestCase):
    def setUp(self):
        self.repo = Repo()
        self.addCleanup(self.repo.remove)
        self.repo.git("checkout", "-q", "-b", "topic")

    def test_branch_without_fragment_fails(self):
        (self.repo.root / "web" / "other.js").write_text("x", encoding="utf-8")
        self.repo.commit()
        errors = changelog.check(self.repo.root, "main")
        self.assertEqual(len(errors), 1)
        self.assertIn("No changelog fragment", errors[0])

    def test_branch_with_fragment_passes(self):
        self.repo.merge(topic=fragment())
        self.assertEqual(changelog.check(self.repo.root, "main"), [])

    def test_branch_editing_history_fails(self):
        (self.repo.root / "web" / "changelog.js").write_text(HISTORY + "\n", encoding="utf-8")
        self.repo.merge(topic=fragment())
        self.assertTrue(any("history" in error for error in changelog.check(self.repo.root, "main")))

    def test_invalid_fragment_fails(self):
        self.repo.merge(topic={"type": "chore", "de": ["x"], "en": ["x"]})
        self.assertEqual(len(changelog.check(self.repo.root, "main")), 1)


if __name__ == "__main__":
    unittest.main()
