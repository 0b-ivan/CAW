# Betrieb, Deploy und CI

Was im Alltag läuft und wo man nachsieht. Die einmalige Einrichtung des
Servers, des Tunnels und der Automatik steht in
[HETZNER-CLOUDFLARE.md](HETZNER-CLOUDFLARE.md); der Ablauf eines Updates mit
eingefrorenem Spielstand in
[KONZEPT-CPP-BACKEND.md Abschnitt 17](../KONZEPT-CPP-BACKEND.md#17-aktualisierung-mit-eingefrorenem-spielstand-ab-09122026).

## Vom PR in die Produktion

1. PR → Workflow **CI** (`ci.yml`): Build ohne Warnungen, `ctest`, Format und
   Lint, Python-Tests, Compose-Smoke, Playwright, Bot-Partie, Lasttest, Restore.
2. Merge nach `main` → CI läuft erneut auf `main`.
3. **Deploy CAW to Hetzner** (`deploy-hetzner.yml`) baut parallel das Image
   `ghcr.io/0b-ivan/caw-server:sha-<commit>`, wartet auf grüne `main`-CI
   (`bin/verify-main-ci`), vergibt Changelog-Versionen als Tags `changelog-X.Y.Z`
   ([CHANGELOG.md](CHANGELOG.md)), pusht erst dann und ruft per SSH
   `bin/deploy-hetzner` auf. Der Host schreibt daraus `web/changelog-releases.json`.
4. Auf dem Host: Räume einfrieren (`POST /internal/quiesce`), auf Redis-Bestätigung
   warten, Server neu starten, HTTPS- und WSS-Prüfung über Cloudflare. Schlägt sie
   fehl, `bin/rollback-hetzner`. Redis, Postgres und Tunnel bleiben stehen.

Dauer: rund 8 Minuten von Push bis live, davon ~7 Minuten CI.

**Status lesen:** Die Zusammenfassung des Deploy-Laufs sagt `DEPLOYED` oder
`UNCHANGED` ([HETZNER-CLOUDFLARE.md Abschnitt 11](HETZNER-CLOUDFLARE.md#11-deploy-status-lesen)).
Sagt ein Lauf `SUPERSEDED`, ist inzwischen ein neuerer Merge da, dessen Lauf
beide Commits ausrollt; der Lauf endet grün, ohne zu deployen. Bis 10.12.2026
endeten solche Läufe rot und färbten das Badge „rollout“ rot, obwohl die
Produktion in Ordnung war.

**Voraussetzungen der Automatik:** GitHub-Environment `production` mit
`CAW_SSH_HOST`, `CAW_SSH_USER`, `CAW_SSH_PRIVATE_KEY`, `CAW_SSH_KNOWN_HOSTS`;
Repo-Variablen `CAW_PRODUCTION_APPROVED=true` und `CAW_AUTO_DEPLOY=true`. Fehlt
eins, ändert ein Merge keinen Server.

## Workflows

| Workflow | Auslöser | Zweck |
|---|---|---|
| `ci.yml` | PR, Push auf `main` | alle Prüfungen, Gate für den Deploy |
| `deploy-hetzner.yml` | Push auf `main`, von Hand | Changelog-Tags setzen, Image bauen, ausrollen, prüfen, ggf. zurückrollen |
| `probe-hetzner.yml` | stündlich (:17), von Hand | `/healthz`, `/metrics` extern 404, WSS-Probe; ohne Secrets. Roter Lauf = Alarm |
| `redis-backup-audit.yml` | täglich 07:17 UTC, von Hand | Redis-Backup in isolierter Umgebung wiederherstellen |
| `feedback-issues.yml` | alle 5 min, von Hand | Feedback → Issues ([FEEDBACK.md](FEEDBACK.md)) |
| `hetzner-ssh-preflight.yml` | Push auf `main`, von Hand | SSH-Zugang nur lesend prüfen |
| `changelog-fragment.yml` | PR | Changelog-Fragment vorhanden und gültig, `changelog.js` unberührt ([CHANGELOG.md](CHANGELOG.md)) |
| `release.yml` | Tag `v*` | Release-Image in GHCR |
| `release-candidate.yml` | von Hand | Release-Kandidat bauen, GHCR-Zugriff prüfen, ohne Deploy |
| `cvh-source-bundle.yml` | von Hand | CVH-Quelldateien herunterladen |

## Skripte in `bin/`

| Skript | Wo | Wofür |
|---|---|---|
| `format`, `lint` | lokal, CI | clang-format auf geänderte Dateien, Lint ohne Upstream-Format zu zerstören |
| `smoke` | lokal, CI | Bereitschaft, statische Dateien, Ausfall/Wiederanlauf von Redis und Postgres (nur Testinstanz) |
| `check-card-grammar.py` | lokal, CI | deutsche Lückenregeln ([cardpacks/README.md](../cardpacks/README.md#prüfen)) |
| `fetch-cvh-sets.py`, `convert-prior99-cards.py` | lokal | Kartenquellen holen bzw. umwandeln |
| `verify-main-ci` | Deploy-Workflow | nur den Commit ausrollen, dessen `main`-CI grün ist |
| `deploy-hetzner`, `rollback-hetzner` | Hetzner, per SSH | Ausrollen mit Freeze; letztes Image zurück |
| `hetzner-preflight.py`, `hetzner-wss-check.mjs`, `hetzner-wss-probe.mjs` | Hetzner, Workflows | Vorabprüfung, WSS über Cloudflare prüfen |
| `restore` | Hetzner | Postgres-Dump zurückspielen (erst in `caw_check` testen) |
| `verify-local-restore`, `verify-local-redis-restore` | Hetzner, CI | Beweis, dass Backups sich wiederherstellen lassen |
| `feedback`, `feedback-issues.py` | Hetzner, Workflow | Feedback lesen, löschen, exportieren ([FEEDBACK.md](FEEDBACK.md)) |
| `usage` | Hetzner | anonyme Nutzungszahlen je Tag ([unten](#nutzungszahlen)) |

Auf dem Host immer aus `/opt/caw` und mit `COMPOSE_PROJECT_NAME=caw`.

## Konfiguration

Nur über Umgebungsvariablen (`deploy/.env`, Vorlage `.env.example` bzw.
`deploy/hetzner/env.example`). Keine Secrets im Repo.

| Variable | Standard | Bedeutung |
|---|---|---|
| `DATABASE_URL` | – (Pflicht) | `postgresql://…` |
| `REDIS_URL` | – (Pflicht) | `tcp://…` |
| `PUBLIC_URL` | `http://localhost:8080` | Basis für QR-Codes und Links |
| `PACKS_DIR` | `/app/packs` | Kartenpacks ([Format](../cardpacks/README.md)) |
| `SESSION_TTL_HOURS` | 24 | Räume ohne Aktivität verfallen danach |
| `RATE_LIMIT_PER_MINUTE` | 60 | Basis aller Rate-Limits; für Lasttests hochsetzen |
| `FREEZE_TIMEOUT_SECONDS` | 60 | Wartezeit auf Redis beim Einfrieren vor dem Deploy |
| `LOG_LEVEL` | `info` | |
| `CAW_BUILD` | `dev` | Build-Kennung in Fußzeile und Feedback |

## Backups

| Was | Dienst | Aufbewahrung | Prüfung |
|---|---|---|---|
| PostgreSQL (Ruhmeshalle, Feedback, Nutzungszahlen) | `backup` (pg_dump, täglich) | 14 Tage | `bin/verify-local-restore` |
| Redis (laufende Räume) | `redis-backup` (RDB) | siehe [HETZNER-CLOUDFLARE.md Abschnitt 10](HETZNER-CLOUDFLARE.md#10-tägliche-lokale-redis-sicherung-und-restore-audit) | `redis-backup-audit.yml` täglich |

Offen: verschlüsselte Offsite-Backups.

## Monitoring

- `docker compose -f deploy/compose.yml --profile monitoring up -d` startet
  Prometheus auf `127.0.0.1:9090` mit den Regeln aus `deploy/monitoring/`.
- `/metrics` ist nur intern erreichbar; von außen 404 (prüft der Probe-Workflow).
- Der stündliche Probe-Workflow ist der Erreichbarkeitsalarm. Dafür müssen
  GitHub-Benachrichtigungen für fehlgeschlagene Workflows an sein.

## Nutzungszahlen

In `/opt/caw`: `COMPOSE_PROJECT_NAME=caw bin/usage` zeigt die letzten 30 Tage mit
Spielbetrieb samt Summe, `bin/usage 365` entsprechend mehr. Quelle ist die Tabelle
`daily_usage` mit drei Summen je deutschem Kalendertag:

- **Gestartet:** Partien, die die Lobby verlassen haben. Eine Revanche zählt neu. Räume
  ohne Start zählen nicht, also auch nicht der Raum des Deploy-Checks.
- **Beendet:** Partien, die beim Endstand ankamen, auch wenn der Host vorzeitig beendet hat.
- **Mitspieler:** Sitzende beim Start, ohne Rando. Wer zwei Partien spielt, zählt doppelt.

Eindeutige Personen gibt es absichtlich nicht: dafür bräuchte es eine Kennung. In die
Tabelle gehören nur Tagessummen, nie Name, IP, Geräte-ID oder Session-Code. Ist
Postgres beim Start oder Ende einer Partie weg, fehlt sie in der Zählung.

## Typische Handgriffe

| Lage | Tun |
|---|---|
| Seite down | Probe-Lauf ansehen; auf dem Host `docker compose -p caw ps`, `logs server` |
| Deploy rot nach dem Neustart | hat sich selbst zurückgerollt; Log des Laufs lesen, Fix per PR |
| Laufende Partien nach Update weg | Redis-Snapshots prüfen, siehe KONZEPT-CPP-BACKEND.md Abschnitt 17 „Grenzen“ |
| Feedback kommt nicht an | [FEEDBACK.md](FEEDBACK.md#wenn-nichts-ankommt) |
| Datenbank zurückholen | `bin/restore caw-<zeit>.dump caw_check`, prüfen, dann ohne Ziel |
