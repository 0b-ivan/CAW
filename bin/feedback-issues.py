#!/usr/bin/env python3
"""Feedback messages and GitHub issues (see .github/workflows/feedback-issues.yml).

Usage: feedback-issues.py open EXPORT_FILE MAPPING_FILE
       feedback-issues.py withdraw WITHDRAWN_FILE FORGET_FILE
       feedback-issues.py expire
       feedback-issues.py status OUTPUT_FILE PUBLISHED_FILE
       feedback-issues.py notify PUBLISHED_FILE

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

withdraw: the reports their senders took back with the status link. WITHDRAWN_FILE holds the
lines of `bin/feedback withdrawn`. A +1 in a card issue's comments is deleted; an issue of its
own gets an empty body, the label zurückgezogen and is closed, unless other reports still
belong to it. GitHub keeps the edit history, so deleting the issue for good stays a manual
step that `notify` reminds of. Every message dealt with goes to FORGET_FILE for
`bin/feedback forget`.

expire: 30 days after an issue was closed, its body loses the context the page sent and the
version and browser. Postgres keeps the message no longer than 180 days anyway.

notify: one issue with the label betrieb, assigned to the repository owner, as long as reports
wait for `bin/feedback approve` or withdrawn issues wait to be deleted. A new waiting report
adds a comment, so GitHub notifies the owner; with nothing left to do the issue is closed.
Only counts and issue numbers go into it, never a visitor's text.

status: the list the feedback page shows, open and closed issues with the label
feedback, with how many messages (+1 included) each has, and which ticket belongs to
which issue. The list names tickets only by their SHA-256: a ticket withdraws its report, so
it must not be readable from the list. PUBLISHED_FILE holds the line of `bin/feedback published`. Only the issue title is shown, never the visitor's text: it stays
"Feedback #n von der Website" until the operator renames the issue on GitHub.
"""
import datetime
import hashlib
import json
import os
import re
import sys
import urllib.error
import urllib.parse
import urllib.request

KINDS = {
    "bug": ("Fehler", "bug"),
    "idea": ("Idee", "enhancement"),
    "card": ("Karte", "card"),
}
REASONS = {"typo": "Tippfehler", "grammar": "Grammatik", "harsh": "Zu krass", "other": "Anderes"}
LABEL = "feedback"
WITHDRAWN = "zurückgezogen"
OPERATIONS = "betrieb"
NEW_LABELS = {
    LABEL: ("ededed", "Anonym über die Website"),
    "card": ("ededed", "Eine Karte aus dem Spiel gemeldet"),
    WITHDRAWN: ("ededed", "Vom Absender zurückgezogen, endgültig löschen"),
    OPERATIONS: ("ededed", "Aufgaben für den Betreiber"),
}
EXPIRE_DAYS = 30
CONTEXT_HEADING = "Was die Seite dabei gesehen hat:"
VERSION_HEADING = "Version und Browser:"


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
        parts += [CONTEXT_HEADING, fenced(message["context"])]
    parts += [VERSION_HEADING, fenced(f"{message['version']}\n{short_browser(message['browser'])}")]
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
        content = response.read()  # DELETE answers 204 without a body
        return json.loads(content) if content else None


def labelled(label, state):
    return github("GET", f"/issues?labels={urllib.parse.quote(label)}&state={state}&per_page=100")


def ensure_labels():
    for name, (color, description) in NEW_LABELS.items():
        try:
            github("POST", "/labels", {"name": name, "color": color, "description": description})
        except urllib.error.HTTPError as error:
            if error.code != 422:  # 422: the label exists already
                raise


# "[Fehler] Kartenstapel flackert" shows as "Kartenstapel flackert"; the kind has its own column.
TITLE_PREFIX = re.compile(r"^\[(Fehler|Idee|Karte)\]\s*")


def ticket_key(ticket):
    """How the public list names a ticket; the page hashes its own tickets the same way."""
    return hashlib.sha256(ticket.encode()).hexdigest()


def status_entry(issue):
    """One row of the public list; None for pull requests and closed withdrawn reports."""
    if "pull_request" in issue:
        return None
    labels = {label["name"] for label in issue.get("labels", [])}
    if WITHDRAWN in labels and issue["state"] != "open":
        return None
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
    """The public list. Each ticket appears only as its hash, because the ticket itself
    withdraws the report."""
    published = published or {}
    reports = {int(issue): int(count) for issue, count in (published.get("reports") or {}).items()}
    entries = [entry for entry in map(status_entry, issues) if entry][:100]
    for entry in entries:
        entry["reports"] = reports.get(entry["number"], 1)
    listed = {entry["number"] for entry in entries}
    tickets = {ticket_key(ticket): int(issue) for ticket, issue in (published.get("tickets") or {}).items()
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


WITHDRAWN_BODY = ("Der Absender hat diese Meldung über den Status-Link zurückgezogen. "
                  "Text, Kontext und Browser sind entfernt.")


def read_lines(path):
    with open(path, encoding="utf-8") as lines:
        return [json.loads(line) for line in lines if line.strip()]


def withdraw_one(report):
    """Empties what the report put on GitHub. A +1 vote only counted, so there is nothing."""
    number = report.get("issue")
    if number is None or report["kind"] == "vote":
        return
    number = int(number)
    # Only the bot's own +1 line counts: a visitor's note further down could quote it.
    start = f"+1 aus dem Spiel (Feedback #{int(report['id'])}),"
    try:
        comments = github("GET", f"/issues/{number}/comments?per_page=100")
    except urllib.error.HTTPError as error:
        if error.code in (404, 410):  # the operator deleted the issue already
            return
        raise
    comment = next((c for c in comments if (c.get("body") or "").startswith(start)
                    and c.get("user", {}).get("type") == "Bot"), None)
    if comment is not None:
        github("DELETE", f"/issues/comments/{int(comment['id'])}")
        return
    change = {"body": WITHDRAWN_BODY}
    if not report.get("others"):
        change.update(state="closed", state_reason="not_planned")
    github("PATCH", f"/issues/{number}", change)
    github("POST", f"/issues/{number}/labels", {"labels": [WITHDRAWN]})


def withdraw(withdrawn_file, forget_file):
    reports = read_lines(withdrawn_file)
    if not reports:
        return
    ensure_labels()
    for report in reports:
        withdraw_one(report)
        with open(forget_file, "a", encoding="utf-8") as forget:
            forget.write(f"{int(report['id'])}\n")
        print(f"Message {report['id']} withdrawn")


def without_details(body):
    """The body up to the context, or up to version and browser; None if neither is there."""
    cuts = [body.find(f"\n\n{heading}\n") for heading in (CONTEXT_HEADING, VERSION_HEADING)]
    cuts = [cut for cut in cuts if cut >= 0]
    if not cuts:
        return None
    return body[:min(cuts)] + f"\n\nKontext, Version und Browser {EXPIRE_DAYS} Tage nach dem Schließen entfernt."


def closed_long_ago(issue, now):
    closed = issue.get("closed_at")
    if not closed:
        return False
    closed_at = datetime.datetime.fromisoformat(closed.replace("Z", "+00:00"))
    return now - closed_at > datetime.timedelta(days=EXPIRE_DAYS)


def expire(now=None):
    now = now or datetime.datetime.now(datetime.timezone.utc)
    # Oldest change first: the issues still to trim come before the ones trimmed already.
    for page in range(1, 6):
        issues = github("GET", f"/issues?labels={LABEL}&state=closed&sort=updated&direction=asc"
                               f"&per_page=100&page={page}")
        for issue in issues:
            body = without_details(issue.get("body") or "")
            if body is not None and "pull_request" not in issue and closed_long_ago(issue, now):
                github("PATCH", f"/issues/{issue['number']}", {"body": body})
                print(f"Issue #{issue['number']}: details removed")
        if len(issues) < 100:
            return


WAITING = re.compile(r"<!-- waiting: (\d+) -->")


def operations_body(waiting, withdrawn):
    """None when there is nothing to do."""
    if not waiting and not withdrawn:
        return None
    parts = [f"<!-- waiting: {waiting} -->"]
    if waiting:
        parts.append(f"**{waiting} Meldung(en) warten auf Freigabe.** Auf dem Server:\n\n"
                     "```sh\ncd /opt/caw && COMPOSE_PROJECT_NAME=caw bin/feedback pending\n```\n\n"
                     "Danach `bin/feedback approve <id> …` oder `bin/feedback reject <id> …`.")
    if withdrawn:
        numbers = ", ".join(f"#{number}" for number in withdrawn)
        parts.append(f"**Zurückgezogen:** {numbers}. Der Text steht noch im Bearbeitungsverlauf. "
                     "Issue löschen (Issue → Delete issue); wenn es offen bleibt, weil andere es "
                     f"auch gemeldet haben, den Verlauf löschen und das Label {WITHDRAWN} entfernen.")
    parts.append("Dieses Issue pflegt `.github/workflows/feedback-issues.yml` und schließt es, "
                 "wenn nichts mehr zu tun ist.")
    return "\n\n".join(parts)


def notify(published_file):
    published = next(iter(read_lines(published_file)), {})
    waiting = max(0, int(published.get("waiting") or 0))
    withdrawn = sorted(issue["number"] for issue in labelled(WITHDRAWN, "all")
                       if "pull_request" not in issue)
    body = operations_body(waiting, withdrawn)
    current = next(iter(labelled(OPERATIONS, "open")), None)
    if current is None:
        if body is not None:
            ensure_labels()
            github("POST", "/issues", {"title": "Feedback: Aufgaben für den Betreiber", "body": body,
                                       "labels": [OPERATIONS],
                                       "assignees": [os.environ["GITHUB_REPOSITORY_OWNER"]]})
            print("Operator issue opened")
        return
    if body is None:
        github("PATCH", f"/issues/{current['number']}", {"state": "closed", "state_reason": "completed"})
        print("Operator issue closed")
        return
    if body != current.get("body"):
        github("PATCH", f"/issues/{current['number']}", {"body": body})
    before = WAITING.search(current.get("body") or "")
    if waiting > (int(before.group(1)) if before else 0):
        # An edit sends no notification, a comment does.
        github("POST", f"/issues/{current['number']}/comments",
               {"body": f"{waiting} Meldung(en) warten jetzt auf Freigabe."})


if __name__ == "__main__":
    if sys.argv[1:2] == ["open"] and len(sys.argv) == 4:
        open_issues(sys.argv[2], sys.argv[3])
    elif sys.argv[1:2] == ["withdraw"] and len(sys.argv) == 4:
        withdraw(sys.argv[2], sys.argv[3])
    elif sys.argv[1:2] == ["expire"] and len(sys.argv) == 2:
        expire()
    elif sys.argv[1:2] == ["status"] and len(sys.argv) == 4:
        write_status(sys.argv[2], sys.argv[3])
    elif sys.argv[1:2] == ["notify"] and len(sys.argv) == 3:
        notify(sys.argv[2])
    else:
        sys.exit(__doc__)
