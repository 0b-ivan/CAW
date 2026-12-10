"""Feedback issues keep anonymous text inert and the workflow stays narrow."""
import importlib.util
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
WORKFLOW = ROOT / ".github" / "workflows" / "feedback-issues.yml"
spec = importlib.util.spec_from_file_location("feedback_issues", ROOT / "bin" / "feedback-issues.py")
feedback_issues = importlib.util.module_from_spec(spec)
spec.loader.exec_module(feedback_issues)


def message(**overrides):
    base = {"id": 7, "kind": "bug", "message": "Karten flackern", "version": "1.3.0",
            "browser": "Mozilla/5.0"}
    base.update(overrides)
    return base


class FeedbackIssueTests(unittest.TestCase):
    def test_title_never_carries_visitor_text(self):
        issue = feedback_issues.issue_for(message(message="@everyone kauft hier"))
        self.assertEqual(issue["title"], "[Fehler] Feedback #7 von der Website")
        self.assertEqual(issue["labels"], ["bug", "feedback"])
        idea = feedback_issues.issue_for(message(kind="idea"))
        self.assertEqual(idea["labels"], ["enhancement", "feedback"])

    def test_text_stays_inside_a_code_block(self):
        text = "@0b-ivan ```\n</details><img src=x> [link](http://spam.example)\n````"
        body = feedback_issues.issue_for(message(message=text))["body"]
        fence = "`````"
        self.assertIn(f"{fence}text\n{text}\n{fence}", body)
        # Nothing of the visitor's text appears outside the fences.
        outside = body.replace(f"{fence}text\n{text}\n{fence}", "")
        self.assertNotIn("@0b-ivan", outside)
        self.assertNotIn("spam.example", outside)

    def test_short_text_gets_the_normal_fence(self):
        self.assertEqual(feedback_issues.fenced("ok"), "```text\nok\n```")

    def test_card_report_names_reason_and_card_in_code_blocks(self):
        issue = feedback_issues.issue_for(message(kind="card", reason="grammar", message="",
                                                  card="@someone ``` Testantwort",
                                                  context="phase: playing\npacks: cloud-edition"))
        self.assertEqual(issue["title"], "[Karte] Grammatik: Feedback #7 aus dem Spiel")
        self.assertEqual(issue["labels"], ["card", "feedback"])
        self.assertIn("````text\n@someone ``` Testantwort\n````", issue["body"])
        self.assertIn("```text\nphase: playing\npacks: cloud-edition\n```", issue["body"])
        self.assertNotIn("Anmerkung", issue["body"])
        noted = feedback_issues.issue_for(message(kind="card", reason="harsh", card="Karte",
                                                  message="viel zu hart"))
        self.assertIn("Anmerkung (ungeprüft):\n\n```text\nviel zu hart\n```", noted["body"])
        self.assertIsNone(feedback_issues.issue_for(message(kind="card", reason="boring", card="x")))

    def test_bug_report_carries_the_game_context(self):
        body = feedback_issues.issue_for(message(context="viewport: 390x844"))["body"]
        self.assertIn("```text\nviewport: 390x844\n```", body)

    def test_unknown_kind_is_skipped(self):
        self.assertIsNone(feedback_issues.issue_for(message(kind="spam")))

    def test_status_list_shows_titles_and_state_only(self):
        def issue(number, title, state, reason=None, labels=("bug", "feedback"), **extra):
            return {"number": number, "title": title, "state": state, "state_reason": reason,
                    "labels": [{"name": name} for name in labels],
                    "html_url": f"https://github.com/0b-ivan/CAW/issues/{number}",
                    "body": "secret visitor text", **extra}
        listed = feedback_issues.status_list([
            issue(58, "[Idee] QR-Code in laufender Session", "open", labels=("enhancement", "feedback")),
            issue(57, "[Fehler] Feedback #2 von der Website", "closed", "completed"),
            issue(56, "Spam", "closed", "not_planned"),
            issue(55, "A pull request", "open", pull_request={}),
            issue(54, "[Karte] Zu krass: Feedback #3 aus dem Spiel", "open", labels=("card", "feedback")),
        ])["items"]
        self.assertEqual([item["number"] for item in listed], [58, 57, 56, 54])
        self.assertEqual(listed[3]["kind"], "card")
        self.assertEqual(listed[3]["title"], "Zu krass: Feedback #3 aus dem Spiel")
        self.assertEqual(listed[0], {"number": 58, "kind": "idea", "title": "QR-Code in laufender Session",
                                     "state": "open", "url": "https://github.com/0b-ivan/CAW/issues/58",
                                     "reports": 1})
        self.assertEqual(listed[1]["title"], "Feedback #2 von der Website")
        self.assertEqual(listed[1]["state"], "done")
        self.assertEqual(listed[2]["state"], "declined")
        self.assertNotIn("secret visitor text", str(listed))

    def test_status_list_counts_reports_and_keeps_only_listed_tickets(self):
        issues = [{"number": 56, "title": "QR-Code", "state": "open", "labels": [{"name": "feedback"}],
                   "html_url": "https://github.com/0b-ivan/CAW/issues/56"}]
        published = {"reports": {"56": 4, "12": 9},
                     "tickets": {"0123456789abcdef": 56, "fedcba9876543210": 12, "not-a-ticket": 56}}
        status = feedback_issues.status_list(issues, published)
        self.assertEqual(status["items"][0]["reports"], 4)
        self.assertEqual(status["tickets"], {"0123456789abcdef": 56})
        self.assertEqual(feedback_issues.status_list(issues)["tickets"], {})

    def test_a_card_with_an_open_issue_becomes_a_comment(self):
        reported = message(kind="card", reason="typo", card="Mein Katze", message="")
        existing = {"number": 61, "body": feedback_issues.issue_for(reported)["body"]}
        other = {"number": 62, "body": "```text\nAndere Karte\n```"}
        again = message(id=9, kind="card", reason="grammar", card="Mein Katze", message="ich auch")
        self.assertEqual(feedback_issues.card_duplicate(again, [other, existing]), 61)
        self.assertIsNone(feedback_issues.card_duplicate(message(kind="card", card="Neu"), [existing]))
        comment = feedback_issues.duplicate_comment(again)
        self.assertTrue(comment.startswith("+1 aus dem Spiel (Feedback #9), Grund: Grammatik"))
        self.assertIn("```text\nich auch\n```", comment)

    def test_issue_names_the_browser_family_only(self):
        agent = ("Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 "
                 "(KHTML, like Gecko) Chrome/158.0.0.0 Safari/537.36")
        body = feedback_issues.issue_for(message(browser=agent))["body"]
        self.assertIn("```text\n1.3.0\nChrome 158 / macOS\n```", body)
        self.assertNotIn("AppleWebKit", body)

    def test_short_browser(self):
        cases = {
            "Mozilla/5.0 (Linux; Android 10; K) AppleWebKit/537.36 (KHTML, like Gecko) "
            "Chrome/131.0.0.0 Mobile Safari/537.36": "Chrome 131 / Android",
            "Mozilla/5.0 (iPhone; CPU iPhone OS 18_1 like Mac OS X) AppleWebKit/605.1.15 "
            "(KHTML, like Gecko) Version/18.1 Mobile/15E148 Safari/604.1": "Safari 18 / iOS",
            "Mozilla/5.0 (Windows NT 10.0; Win64; x64; rv:133.0) Gecko/20100101 Firefox/133.0":
                "Firefox 133 / Windows",
            "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) "
            "Chrome/131.0.0.0 Safari/537.36 Edg/131.0.0.0": "Edge 131 / Windows",
            "Mozilla/5.0 (Linux; Android 14; SAMSUNG SM-S918B) AppleWebKit/537.36 (KHTML, like Gecko) "
            "SamsungBrowser/26.0 Chrome/122.0.0.0 Mobile Safari/537.36": "Samsung Internet 26 / Android",
            "Mozilla/5.0 (iPhone; CPU iPhone OS 18_1 like Mac OS X) AppleWebKit/605.1.15 "
            "(KHTML, like Gecko) CriOS/131.0.6778.73 Mobile/15E148 Safari/604.1": "Chrome 131 / iOS",
            "curl/8.5.0": "anderer Browser / anderes System",
            "": "anderer Browser / anderes System",
        }
        for agent, expected in cases.items():
            self.assertEqual(feedback_issues.short_browser(agent), expected, agent)

    def test_status_list_says_how_many_wait_for_release(self):
        self.assertEqual(feedback_issues.status_list([], {"pending": 3})["pending"], 3)
        self.assertEqual(feedback_issues.status_list([])["pending"], 0)

    def test_workflow_is_scheduled_narrow_and_marks_after_creating(self):
        workflow = WORKFLOW.read_text(encoding="utf-8")
        self.assertIn("schedule:", workflow)
        self.assertIn("issues: write", workflow)
        self.assertNotIn("contents: write", workflow)
        self.assertIn("bin/feedback export", workflow)
        self.assertIn("bin/feedback mark", workflow)
        self.assertLess(workflow.index("feedback-issues.py"), workflow.index("bin/feedback mark"))
        self.assertIn("StrictHostKeyChecking=yes", workflow)
        self.assertIn("cancel-in-progress: false", workflow)
        self.assertIn("feedback-issues.py open", workflow)
        self.assertIn("feedback-issues.py status", workflow)
        self.assertIn("bin/feedback published", workflow)
        self.assertIn("web/feedback-status.json", (ROOT / ".gitignore").read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
