# Architektur

Überblick für den Einstieg. Die Entscheidungen dahinter stehen in
[KONZEPT-CPP-BACKEND.md](KONZEPT-CPP-BACKEND.md) (hat Vorrang), die Budgets in
[KONZEPT.md](KONZEPT.md) Abschnitt 5a. Das Schaubild der Komponenten steht im
[README](../README.md#architektur).

> KONZEPT.md Abschnitt 5 zeigt noch den ursprünglichen Node.js-Entwurf. Gebaut
> wurde C++; maßgeblich ist diese Seite plus das C++-Konzept.

## Komponenten

| Teil | Technik | Aufgabe |
|---|---|---|
| Handy, Host, Big Screen | statisches HTML/CSS/JS in `web/`, kein Framework, kein Build | Absichten schicken, Zustände anzeigen |
| Caddy | `deploy/Caddyfile`, `deploy/Caddyfile.hetzner` | statische Dateien, `/api` und `/ws` an den Server |
| Server | C++20, uWebSockets, nlohmann/json | Spiellogik, REST, WebSocket, Rate-Limits, `/healthz`, `/metrics` |
| Redis | AOF, `noeviction` | laufende Sessions als Snapshot (`session:{code}`, TTL `SESSION_TTL_HOURS`) |
| PostgreSQL | libpqxx | Ruhmeshalle (`players`, `winning_lines`), Feedback (`feedback`, 180 Tage), anonyme Tagessummen (`daily_usage`) |
| Backups | Dienste `backup` (pg_dump, 14 Tage) und `redis-backup` (RDB) | siehe [operations/BETRIEB.md](operations/BETRIEB.md) |
| Prometheus | optionales Compose-Profil `monitoring` | Alarmregeln in `deploy/monitoring/` |

## Netzweg in Produktion

```
Handy ──HTTPS/WSS──► Cloudflare ──Tunnel──► Hetzner: Caddy 127.0.0.1:18081 ──► server:8080
                                                                              ├─► Redis
                                                                              └─► PostgreSQL
```

Kein öffentlicher Origin-Port, kein DNS-Eintrag auf die Hetzner-IP. Einrichtung:
[operations/HETZNER-CLOUDFLARE.md](operations/HETZNER-CLOUDFLARE.md).

## Prozess und Threads

- **Thread 1, uWebSockets-Loop:** besitzt alle Sessions. WebSocket-Nachricht →
  `Protocol` → `Session` → Spielregeln → Frames an Sitze und Big Screens →
  Snapshot-Kopie in die Warteschlange. Timer alle 250 ms für Uhren.
- **Thread 2, Persistenz:** schreibt den jeweils neuesten Snapshot je Raum nach
  Redis, Rundenende/Spielende/Feedback nach Postgres.
- Keine weiteren Threads, keine Locks in der Spiellogik. Der heiße Pfad fasst
  keine Datenbank an.

Ablaufdiagramm: [KONZEPT-CPP-BACKEND.md Abschnitt 6](KONZEPT-CPP-BACKEND.md#6-ablauf-im-prozess).

## Code-Landkarte

| Ordner | Inhalt |
|---|---|
| `server/src/game/` | Spielregeln aus der X4-Firmware (`CardPartyCore.h` Kern, `CardPartyTable.h` Uhren/Pause, `CardPartySessions.h` Sitze, `CardPartySentence.h` Satzbau, `CardPartyDeckSet.h` Pack-Mischung). Herkunft: `UPSTREAM.md`. |
| `server/src/session/` | `Session` (eine Partie), `SessionRegistry` (Code → Session), `Codes` (Codes, Tickets), `PlayerWords`, `RoomExtras` (eigene Karten, Vorschläge) |
| `server/src/net/` | `Server` (Routen, Sockets, Rate-Limits), `Protocol` (Live-Spiel-JSON), `Messages` (Snapshots, REST-JSON), `Metrics`, `RateLimiter`. **Nur `Protocol` und `Messages` fassen JSON an.** |
| `server/src/store/` | `PersistQueue` (Thread 2), `RedisStore`, `PostgresStore`, `FameCache`, `Health` |
| `server/src/packs/` | `PackLibrary` (lädt `PACKS_DIR`), `CsvPack`, `JokerList`, `SyntheticPack` (Testkarten ohne Packs) |
| `server/tests/` | doctest, je Bereich ein Ordner |
| `web/` | `index.html` (Start), `play/` (Handy und Host), `screen/` (Big Screen), `feedback.*`, `changelog.*`, `lizenzen.html`, `datenschutz.html`, `translations.js` (DE/EN) |
| `web/tests/` | Playwright: `landing.cjs`, `play.cjs` |
| `tests/` | Python-Tests für Skripte und Packs, `bots/` (Bot-Partie), `load/` (Lasttest) |
| `assets/cardpacks/` | Kartenpacks, je Quelle ein Ordner mit `packs.json` ([Format](cardpacks/README.md)) |
| `deploy/` | Compose-Dateien, Dockerfile, Caddy, Backup-Skripte, Monitoring |
| `bin/` | Betriebs- und Prüfskripte ([Übersicht](operations/BETRIEB.md#skripte-in-bin)) |

## Schnittstellen

| Weg | Zweck | Doku |
|---|---|---|
| `POST /api/sessions` | Raum anlegen, gibt Code und Host-Token | [README: Server-Protokoll](../README.md#server-protokoll) |
| `GET /api/sessions/{code}` | öffentlicher Raumstatus | dito |
| `WS /ws/{code}` | Live-Spiel: `join`, `resume`, `host`, `start`, `submit`, `judge`, … | [KONZEPT-CPP-BACKEND.md Abschnitt 7](KONZEPT-CPP-BACKEND.md#7-schnittstellen) |
| `GET /api/fame` | Ruhmeshalle aus dem Cache (nur wer eingewilligt hat, `players.listed`) | KONZEPT-CPP-BACKEND.md Abschnitt 7 |
| `POST /api/fame/forget` | Austragen: löscht alles zur Geräte-ID | dito |
| `GET /api/packs` | geladene Packs mit Lizenz und Rechteinhaber | [cardpacks/README.md](cardpacks/README.md) |
| `GET/PUT /api/sessions/{code}/cards` | eigene Karten des Raums (Host-Editor, nur mit Host-Token) | KONZEPT-CPP-BACKEND.md Abschnitt 14 |
| `GET/POST /api/sessions/{code}/proposals[/review]` | Kartenvorschläge der Spieler, Freigabe durch den Host | KONZEPT-CPP-BACKEND.md Abschnitt 14a |
| `POST /api/feedback` | Feedback, Kartenmeldung, +1 | [operations/FEEDBACK.md](operations/FEEDBACK.md) |
| `POST /internal/quiesce` | Räume vor dem Deploy einfrieren (nur intern) | KONZEPT-CPP-BACKEND.md Abschnitt 17 |
| `/healthz`, `/metrics` | Bereitschaft, Prometheus (extern 404) | [operations/BETRIEB.md](operations/BETRIEB.md) |

## Grundsätze

- **Server ist autoritativ.** Clients schicken Absichten, nie Ergebnisse.
- **Kein Spieler sieht fremde Hände.** Der Big Screen bekommt nur öffentliche Daten.
- **Konfiguration nur über Umgebungsvariablen**, Liste in
  [operations/BETRIEB.md](operations/BETRIEB.md#konfiguration).
- Feste Grenzen: 3–12 Spieler (Firmware: 8, erweitert mit
  [Issue #65](https://github.com/0b-ivan/CAW/issues/65)), Hand bis 12,
  16 Kategorien. Packs: bis zu 16 statt 8 wie auf der X4 (Dez. 2026).
