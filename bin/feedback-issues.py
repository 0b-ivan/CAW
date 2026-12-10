#!/usr/bin/env python3
"""Feedback messages and GitHub issues (see .github/workflows/feedback-issues.yml).

Usage: feedback-issues.py open EXPORT_FILE MAPPING_FILE
       feedback-issues.py status OUTPUT_FILE PUBLISHED_FILE

open: one public issue per message. EXPORT_FILE holds the lines of `bin/feedback export`. For every issue opened, the line
"<message id> <issue number>" is appended to MAPPING_FILE at once, so a crash halfway
through still lets the workflow mark the messages that already have an issue.

The text comes from anonymous visitors. It never goes into the title, and the body puts
it in code blocks, so mentions, links, images and HTML in it stay inert.

A card that already has an open issue gets a comment there instead of a new issue.

Only messages the operator released with `bin/feedback approve` are exported; nothing a
visitor writes goes public unread.

The issue names the browser only as family, major version and system ("Chrome 158 / macOS"),
never the full user agent: together with the time of the issue that would point at a device.

status: the list the feedback page shows, open and closed issues with the label
feedback, with how many messages (+1 included) each has, and which ticket belongs to
which issue. PUBLISHED_FILE holds the line of `bin/feedback published`. Only the issue title is shown, never the visitor's text: it stays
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


# First match wins: Edge, Opera and Samsung Internet also say "Chrome", Chrome also says "Safari".
BROWSERS = [("Edge", r"Edg(?:A|iOS)?/(\d+)"), ("Opera", r"OPR/(\d+)"),
            ("Samsung Internet", r"SamsungBrowser/(\d+)"), ("Firefox", r"(?:Firefox|FxiOS)/(\d+)"),
            ("Chrome", r"(?:Chrome|CriOS)/(\d+)"), ("Safari", r"Version/(\d+)[.\d]* .*Safari/")]
SYSTEMS = [("iOS", r"iPhone|iPad|iPod"), ("Android", r"Android"), ("Windows", r"Windows"),
           ("ChromeOS", r"CrOS"), ("macOS", r"Macintosh|Mac OS X"), ("Linux", r"Linux")]


def short_browser(agent):
    """"Chrome 158 / macOS": enough to reproduce a bug, too little to point at a device."""
    browser = next((f"{name} {match.group(1)}" for name, pattern in BROWSERS
                    if (match := re.search(pattern, agent))), "anderer Browser")
    system = next((name for name, pattern in SYSTEMS if re.search(pattern, agent)), "anderes System")
    return f"{browser} / {system}"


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
    parts += ["Version und Browser:", fenced(f"{message['version']}\n{short_browser(message['browser'])}")]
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


def status_list(issues, published=None):
    """The public list. Tickets are random bookmarks, not secrets: they only point to
    issues that are public anyway."""
    published = published or {}
    reports = {int(issue): int(count) for issue, count in (published.get("reports") or {}).items()}
    entries = [entry for entry in map(status_entry, issues) if entry][:100]
    for entry in entries:
        entry["reports"] = reports.get(entry["number"], 1)
    listed = {entry["number"] for entry in entries}
    tickets = {ticket: int(issue) for ticket, issue in (published.get("tickets") or {}).items()
               if re.fullmatch(r"[0-9a-f]{16}", ticket) and int(issue) in listed}
    pending = max(0, int(published.get("pending") or 0))
    return {"items": entries, "tickets": tickets, "pending": pending}


def write_status(output_file, published_file):
    issues = github("GET", f"/issues?labels={LABEL}&state=all&sort=created&direction=desc&per_page=100")
    with open(published_file, encoding="utf-8") as lines:
        published = next((json.loads(line) for line in lines if line.strip()), {})
    with open(output_file, "w", encoding="utf-8") as output:
        json.dump(status_list(issues, published), output, ensure_ascii=False)
    print(f"{len(issues)} feedback issue(s) listed")


def card_duplicate(message, open_cards):
    """The open issue that already reports this card, if any."""
    block = fenced(message.get("card", ""))
    return next((issue["number"] for issue in open_cards if block in (issue.get("body") or "")), None)


def duplicate_comment(message):
    reason = REASONS.get(message.get("reason"), "Anderes")
    parts = [f"+1 aus dem Spiel (Feedback #{int(message['id'])}), Grund: {reason}"]
    if message["message"]:
        parts += ["Anmerkung (ungeprüft):", fenced(message["message"])]
    return "\n\n".join(parts)


def open_issues(export_file, mapping_file):
    with open(export_file, encoding="utf-8") as lines:
        messages = [json.loads(line) for line in lines if line.strip()]
    if not messages:
        print("No new feedback.")
        return
    ensure_labels()
    open_cards = github("GET", "/issues?labels=card&state=open&per_page=100")
    for message in messages:
        issue = issue_for(message)
        if issue is None:
            print(f"Skipping message {message.get('id')}: unknown kind or reason", file=sys.stderr)
            continue
        number = card_duplicate(message, open_cards) if message["kind"] == "card" else None
        if number is not None:
            github("POST", f"/issues/{number}/comments", {"body": duplicate_comment(message)})
        else:
            created = github("POST", "/issues", issue)
            number = created["number"]
            if message["kind"] == "card":
                open_cards.append(created)
        with open(mapping_file, "a", encoding="utf-8") as mapping:
            mapping.write(f"{int(message['id'])} {int(number)}\n")
        print(f"Message {message['id']} -> issue #{number}")


if __name__ == "__main__":
    if sys.argv[1:2] == ["open"] and len(sys.argv) == 4:
        open_issues(sys.argv[2], sys.argv[3])
    elif sys.argv[1:2] == ["status"] and len(sys.argv) == 4:
        write_status(sys.argv[2], sys.argv[3])
    else:
        sys.exit(__doc__)
