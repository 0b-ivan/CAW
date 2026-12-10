"""Structural and grammar checks for the Cloud Edition pack; card wording isn't copied into tests."""

import csv
import json
import re
import subprocess
import sys
import unittest
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PACK = ROOT / "assets" / "cardpacks" / "cloud-edition"


def read_cards():
    with (PACK / "cloud.csv").open(encoding="utf-8", newline="") as source:
        reader = csv.reader(source, strict=True)
        header = next(reader)
        return header, list(reader)


class CloudEditionPackTests(unittest.TestCase):
    def test_inventory_and_caw_format(self):
        header, rows = read_cards()
        self.assertEqual(header, ["typ", "text"])
        self.assertEqual(Counter(kind for kind, _ in rows), {"b": 100, "w": 528})
        self.assertEqual(len({text for _, text in rows}), len(rows))
        for kind, text in rows:
            self.assertTrue(text)
            self.assertEqual(text, text.strip())
            self.assertLessEqual(len(text.encode("utf-8")), 300)
            self.assertTrue(all(ord(letter) >= 32 for letter in text))
            if kind == "b":
                self.assertIn(text.count("___"), {1, 2, 3})
            else:
                self.assertNotIn("___", text)

    def test_every_blank_is_followed_by_punctuation(self):
        # White cards may end in a relative clause; text after a blank would be swallowed by it.
        _, rows = read_cards()
        for kind, text in rows:
            if kind == "b":
                self.assertIsNone(re.search(r"___(?![.:?!]|$)", text), text)

    def test_grammar_checker_finds_nothing(self):
        result = subprocess.run(
            [sys.executable, "-I", str(ROOT / "bin" / "check-card-grammar.py"), str(PACK / "cloud.csv")],
            capture_output=True, text=True, check=False)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("Regelverstöße einzelner Karten: 0", result.stdout)

    def test_jokers_are_answers_of_the_pack(self):
        _, rows = read_cards()
        answers = {text for kind, text in rows if kind == "w"}
        lines = (PACK / "jokers.txt").read_text(encoding="utf-8").splitlines()
        jokers = [line for line in lines if line.strip() and not line.startswith("#")]
        self.assertGreaterEqual(len(jokers), 26)  # 5–10 % of the white cards
        self.assertLessEqual(len(jokers), 53)
        self.assertEqual(len(set(jokers)), len(jokers))
        self.assertTrue(set(jokers) <= answers, set(jokers) - answers)

    def test_manifest_is_credited_opt_in_and_in_aws_mode(self):
        manifest = json.loads((PACK / "packs.json").read_text(encoding="utf-8"))
        self.assertEqual(len(manifest["packs"]), 1)
        pack = manifest["packs"][0]
        self.assertEqual(pack["id"], "cloud-edition")
        self.assertEqual(pack["file"], "cloud.csv")
        self.assertEqual(pack["language"], "de")
        self.assertEqual(pack["license"], "CC BY 4.0")
        self.assertIn("Geisersoft", pack["rightsHolder"])
        self.assertIn("cards-against-the-cloud", pack["sourceUrl"])
        self.assertIs(pack["defaultSelected"], False)
        self.assertIs(pack["awsMode"], True)
        self.assertEqual(pack["jokers"], "jokers.txt")
        attribution = (PACK / "ATTRIBUTION.md").read_text(encoding="utf-8")
        for needle in ("Geisersoft", "CC BY 4.0", "Changes by CAW", "own cards"):
            self.assertIn(needle, attribution)


if __name__ == "__main__":
    unittest.main()
