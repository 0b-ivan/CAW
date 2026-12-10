# Feedback-System

Besucher melden Fehler, Ideen und Karten ohne GitHub-Konto. Jede Meldung wird
ein öffentliches GitHub-Issue. Seit 1.3.0, erweitert in 1.4.0, 1.6.0 und 1.7.0
(siehe [`web/changelog.js`](../../web/changelog.js)).

## Weg einer Meldung

```
Browser ── POST /api/feedback ──► Server ──► PersistQueue ──► Postgres `feedback`
                                                                   │
GitHub Actions `feedback-issues.yml` (alle 5 min, SSH auf Hetzner) ◄─┘
  bin/feedback export ─► bin/feedback-issues.py open ─► Issue (Label feedback)
  bin/feedback mark   ◄─ Issue-Nummer zurück an die Meldung
  bin/feedback published ─► bin/feedback-issues.py status ─► web/feedback-status.json
```

- **Einstiege:** `/feedback.html` und im Spiel `≡` → FEEDBACK bzw. KARTE MELDEN.
- **Arten (`kind`):** `bug` → Label `bug`, `idea` → `enhancement`, `card` →
  Label `card`, `vote` = +1 auf ein bestehendes Issue (kein neues Issue).
- **Gespeichert:** Art, Text, Version, Browser-Kennung, bei Bedarf Kontext
  (Spielphase, Packs, Bildschirm, letzte Fehler; vor dem Senden sichtbar),
  Karte und Grund, Ticket, Issue-Nummer. **Keine IP, keine Geräte-ID.**
  Löschung nach 180 Tagen (`PostgresStore::kKeepDays`).
- **Ticket:** Jede Meldung bekommt eine zufällige 16-stellige Hex-Kennung;
  `/feedback.html?t=<ticket>` zeigt, was daraus wurde (DEINE MELDUNGEN).
- **Doppelte Kartenmeldung:** Gibt es zur Karte schon ein offenes Issue, wird
  ein Kommentar daraus statt eines neuen Issues.
- **Speichern schlägt fehl:** Der Server antwortet 503 und versucht es weiter;
  der Besucher sieht kein falsches „Danke“.
- Kein GitHub-Token liegt auf dem Server; das Issue legt der Workflow an.

## Schutz gegen Missbrauch

| Grenze | Wert in Produktion | Code |
|---|---|---|
| Fehler und Ideen pro IP | 3 sofort, dann 1 je 20 min (3/h) | `Server.cpp`, `feedbackLimit_` |
| Kartenmeldungen und +1 pro IP | 5 sofort, dann 1 je 6 min (10/h) | `cardReportLimit_` |
| Alle Besucher zusammen | 60/h | `Server::kFeedbackPerHour` |
| Länge | 10–4 000 Zeichen | `Messages::kFeedbackMaxCharacters` |
| Honeypot | Feld `website` muss leer sein | `Messages::readFeedback` |

Die IP-Grenzen leben nur im Speicher und skalieren mit
`RATE_LIMIT_PER_MINUTE`. Ein echtes Limit pro Person gibt es ohne Konten
nicht (VPN, CGNAT). Eine zusätzliche Cloudflare-Regel ist offen:
[#69](https://github.com/0b-ivan/CAW/issues/69).

## Moderation

- Neue Issues heißen „Feedback #n von der Website“; der Text des Besuchers
  steht nur im Body, in Codeblöcken (Erwähnungen, Links, HTML bleiben wirkungslos).
- **Öffentlich auf der Feedback-Seite erscheint nur der Issue-Titel.** Wer
  eine Meldung sichtbar beschreiben will, benennt das Issue auf GitHub um.
- Erledigt = Issue schließen. Abgelehnt = schließen als *not planned*.
- Spam: Issue schließen, Meldung auf dem Server löschen (siehe unten).

## Handgriffe auf dem Server

```sh
cd /opt/caw
COMPOSE_PROJECT_NAME=caw bin/feedback          # die 50 neuesten Meldungen
COMPOSE_PROJECT_NAME=caw bin/feedback 200      # die 200 neuesten
COMPOSE_PROJECT_NAME=caw bin/feedback delete 17
```

`export`, `mark` und `published` ruft nur der Workflow auf.

## Wenn nichts ankommt

- GitHub startet geplante Workflows oft 10–20 Minuten zu spät. Erst dann
  nachsehen, oder den Workflow „Feedback to GitHub issues“ von Hand starten.
- Der Workflow braucht das Environment `production` (SSH-Schlüssel,
  `known_hosts`), dasselbe wie der Deploy.
- `bin/feedback` auf dem Server zeigt, ob die Meldung in Postgres liegt und ob
  sie schon eine Issue-Nummer hat.
