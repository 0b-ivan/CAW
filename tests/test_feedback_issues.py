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

    def test_unknown_kind_is_skipped(self):
        self.assertIsNone(feedback_issues.issue_for(message(kind="spam")))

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


if __name__ == "__main__":
    unittest.main()
