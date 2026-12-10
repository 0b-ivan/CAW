#!/usr/bin/env python3
"""Feedback messages and GitHub issues (see .github/workflows/feedback-issues.yml).

Usage: feedback-issues.py open EXPORT_FILE MAPPING_FILE
       feedback-issues.py status OUTPUT_FILE

open: one public issue per message. EXPORT_FILE holds the lines of `bin/feedback export`. For every issue opened, the line
"<message id> <issue number>" is appended to MAPPING_FILE at once, so a crash halfway
through still lets the workflow mark the messages that already have an issue.

The text comes from anonymous visitors. It never goes into the title, and the body puts
it in code blocks, so mentions, links, images and HTML in it stay inert.

status: the list the feedback page shows, open and closed issues with the label
feedback. Only the issue title is shown, never the visitor's text: it stays
"Feedback #n von der Website" until the operator renames the issue on GitHub.
"""
import json
import os
import re
import sys
import urllib.error
import urllib.request

KINDS = {
    "bug": ("Fehler", "bug"),
    "idea": ("Idee", "enhancement"),
    "card": ("Karte", "card"),
}
REASONS = {"typo": "Tippfehler", "grammar": "Grammatik", "harsh": "Zu krass", "other": "Anderes"}
LABEL = "feedback"
NEW_LABELS = {
    LABEL: ("ededed", "Anonym über die Website"),
    "card": ("ededed", "Eine Karte aus dem Spiel gemeldet"),
}


def fenced(text):
    """A code block no backtick run inside the text can close."""
    longest = max((len(run) for run in re.findall(r"`+", text)), default=0)
    fence = "`" * max(3, longest + 1)
    return f"{fence}text\n{text}\n{fence}"


def issue_for(message):
    """Title, body and labels for one exported message; None if kind or reason is unknown."""
    if message.get("kind") not in KINDS:
        return None
    name, label = KINDS[message["kind"]]
    number = int(message["id"])
    parts = []
    if message["kind"] == "card":
        reason = REASONS.get(message.get("reason"))
        if reason is None:
            return None
        title = f"[{name}] {reason}: Feedback #{number} aus dem Spiel"
        parts += ["Eine Karte wurde im Spiel gemeldet. Grund: " + reason, "Karte:",
                  fenced(message["card"])]
        if message["message"]:
            parts += ["Anmerkung (ungeprüft):", fenced(message["message"])]
    else:
        title = f"[{name}] Feedback #{number} von der Website"
        parts += ["Anonym über die Website eingegangen. Ungeprüfter Text:", fenced(message["message"])]
    if message.get("context"):
        parts += ["Was die Seite dabei gesehen hat:", fenced(message["context"])]
    parts += ["Version und Browser:", fenced(f"{message['version']}\n{message['browser']}")]
    return {"title": title, "body": "\n\n".join(parts), "labels": [label, LABEL]}


def github(method, path, payload=None):
    request = urllib.request.Request(
        f"https://api.github.com/repos/{os.environ['GITHUB_REPOSITORY']}{path}",
        data=None if payload is None else json.dumps(payload).encode(),
        method=method,
        headers={
            "Authorization": f"Bearer {os.environ['GITHUB_TOKEN']}",
            "Accept": "application/vnd.github+json",
            "X-GitHub-Api-Version": "2022-11-28",
        },
    )
    with urllib.request.urlopen(request, timeout=30) as response:
        return json.load(response)


def ensure_labels():
    for name, (color, description) in NEW_LABELS.items():
        try:
            github("POST", "/labels", {"name": name, "color": color, "description": description})
        except urllib.error.HTTPError as error:
            if error.code != 422:  # 422: the label exists already
                raise


# "[Fehler] Kartenstapel flackert" shows as "Kartenstapel flackert"; the kind has its own column.
TITLE_PREFIX = re.compile(r"^\[(Fehler|Idee|Karte)\]\s*")


def status_entry(issue):
    """One row of the public list; None for pull requests."""
    if "pull_request" in issue:
        return None
    labels = {label["name"] for label in issue.get("labels", [])}
    if issue["state"] == "open":
        state = "open"
    elif issue.get("state_reason") == "not_planned":
        state = "declined"
    else:
        state = "done"
    return {
        "number": issue["number"],
        "kind": "card" if "card" in labels else "bug" if "bug" in labels else "idea",
        "title": TITLE_PREFIX.sub("", issue["title"])[:200],
        "state": state,
        "url": issue["html_url"],
    }


def status_list(issues):
    entries = [entry for entry in map(status_entry, issues) if entry]
    return {"items": entries[:100]}


def write_status(output_file):
    issues = github("GET", f"/issues?labels={LABEL}&state=all&sort=created&direction=desc&per_page=100")
    with open(output_file, "w", encoding="utf-8") as output:
        json.dump(status_list(issues), output, ensure_ascii=False)
    print(f"{len(issues)} feedback issue(s) listed")


def open_issues(export_file, mapping_file):
    with open(export_file, encoding="utf-8") as lines:
        messages = [json.loads(line) for line in lines if line.strip()]
    if not messages:
        print("No new feedback.")
        return
    ensure_labels()
    for message in messages:
        issue = issue_for(message)
        if issue is None:
            print(f"Skipping message {message.get('id')}: unknown kind or reason", file=sys.stderr)
            continue
        number = github("POST", "/issues", issue)["number"]
        with open(mapping_file, "a", encoding="utf-8") as mapping:
            mapping.write(f"{int(message['id'])} {int(number)}\n")
        print(f"Message {message['id']} -> issue #{number}")


if __name__ == "__main__":
    if sys.argv[1:2] == ["open"] and len(sys.argv) == 4:
        open_issues(sys.argv[2], sys.argv[3])
    elif sys.argv[1:2] == ["status"] and len(sys.argv) == 3:
        write_status(sys.argv[2])
    else:
        sys.exit(__doc__)
