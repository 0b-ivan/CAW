#!/usr/bin/env python3
"""Open one public GitHub issue per feedback message (see .github/workflows/feedback-issues.yml).

Usage: feedback-issues.py EXPORT_FILE MAPPING_FILE
EXPORT_FILE holds the lines of `bin/feedback export`. For every issue opened, the line
"<message id> <issue number>" is appended to MAPPING_FILE at once, so a crash halfway
through still lets the workflow mark the messages that already have an issue.

The text comes from anonymous visitors. It never goes into the title, and the body puts
it in code blocks, so mentions, links, images and HTML in it stay inert.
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
}
LABEL = "feedback"


def fenced(text):
    """A code block no backtick run inside the text can close."""
    longest = max((len(run) for run in re.findall(r"`+", text)), default=0)
    fence = "`" * max(3, longest + 1)
    return f"{fence}text\n{text}\n{fence}"


def issue_for(message):
    """Title, body and labels for one exported message; None if the kind is unknown."""
    if message.get("kind") not in KINDS:
        return None
    name, label = KINDS[message["kind"]]
    title = f"[{name}] Feedback #{int(message['id'])} von der Website"
    body = "\n\n".join([
        "Anonym über caw.obivan.org/feedback.html eingegangen. Ungeprüfter Text:",
        fenced(message["message"]),
        "Version und Browser:",
        fenced(f"{message['version']}\n{message['browser']}"),
    ])
    return {"title": title, "body": body, "labels": [label, LABEL]}


def github(method, path, payload):
    request = urllib.request.Request(
        f"https://api.github.com/repos/{os.environ['GITHUB_REPOSITORY']}{path}",
        data=json.dumps(payload).encode(),
        method=method,
        headers={
            "Authorization": f"Bearer {os.environ['GITHUB_TOKEN']}",
            "Accept": "application/vnd.github+json",
            "X-GitHub-Api-Version": "2022-11-28",
        },
    )
    with urllib.request.urlopen(request, timeout=30) as response:
        return json.load(response)


def ensure_label():
    try:
        github("POST", "/labels", {"name": LABEL, "color": "ededed",
                                   "description": "Anonym über die Website"})
    except urllib.error.HTTPError as error:
        if error.code != 422:  # 422: the label exists already
            raise


def main(export_file, mapping_file):
    with open(export_file, encoding="utf-8") as lines:
        messages = [json.loads(line) for line in lines if line.strip()]
    if not messages:
        print("No new feedback.")
        return
    ensure_label()
    for message in messages:
        issue = issue_for(message)
        if issue is None:
            print(f"Skipping message {message.get('id')}: unknown kind", file=sys.stderr)
            continue
        number = github("POST", "/issues", issue)["number"]
        with open(mapping_file, "a", encoding="utf-8") as mapping:
            mapping.write(f"{int(message['id'])} {int(number)}\n")
        print(f"Message {message['id']} -> issue #{number}")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
