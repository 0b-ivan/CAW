# CAW – Cards Against Whatever (Web)

Partyspiel für 3–12 Handys im Browser, plus optionaler Big Screen (TV, Beamer,
Laptop). Port des CrossPlay-X4-Spiels aus `0b-ivan/inx-4x-pro`
(`src/apps_local/cardparty/`) auf einen eigenen Server in Docker.

Lies vor jeder Arbeit: [docs/KONZEPT.md](docs/KONZEPT.md) (Regeln,
Performance-Budgets), [docs/KONZEPT-CPP-BACKEND.md](docs/KONZEPT-CPP-BACKEND.md)
(Backend in C++, **hat Vorrang** vor KONZEPT.md bei Technik-Fragen),
[docs/UI-KONZEPT.md](docs/UI-KONZEPT.md) (Gestaltung, Ansichten, Big Screen),
[docs/ROADMAP.md](docs/ROADMAP.md), [docs/TODO.md](docs/TODO.md). Was dort
entschieden ist, gilt; wer davon abweichen will, ändert zuerst das Konzept und
begründet es.

**Oberstes Ziel: lesbarer, wartbarer, pragmatischer Code.** Keine cleveren
Tricks, keine unnötigen Abstraktionen. Lieber zehn klare Zeilen als drei
schlaue. Sicherheit so viel wie nötig, nicht so viel wie möglich.

## Stack

- Backend `server/`: C++20, CMake, uWebSockets (HTTP + WebSocket), nlohmann/json,
  libpqxx (Postgres), redis-plus-plus (Redis), doctest (Tests)
- Spielregeln `server/src/game/`: übernommen aus der X4-Firmware, nicht neu geschrieben
- Frontend `web/`: statisches HTML, CSS, JavaScript-Module; kein Framework, kein Build-Schritt
- Docker Compose `deploy/`: `caddy` (TLS, statische Dateien), `server`, `redis`, `postgres`

## Befehle

```sh
cmake -S server -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
ctest --test-dir build --output-on-failure      # muss vor jedem Commit grün sein
./bin/format                                     # clang-format auf geänderte Dateien
docker compose -f deploy/compose.dev.yml up     # lokal
docker compose -f deploy/compose.yml up -d      # Produktion
```

Gibt es einen dieser Befehle noch nicht, ist das Teil der aktuellen Aufgabe,
nicht ein Grund, ihn zu überspringen.

## Regeln

- **Spielregeln nicht neu erfinden.** Die Firmware hat sie getestet. Beim
  Portieren die Quelle (Datei im X4-Repo) im Commit nennen und den passenden
  Test mitportieren.
- **Server ist autoritativ.** Clients schicken Absichten, nie Ergebnisse.
  JSON wird nur in `server/src/net/` gelesen und geschrieben:
  `Protocol.cpp` (Live-Spiel über WebSocket), `Messages.cpp` (Snapshots, REST).
- **Ein Thread besitzt alle Sessions** (der uWebSockets-Loop). Der
  Persistenz-Thread bekommt nur Kopien über die Warteschlange. Keine weiteren
  Threads, keine Locks in der Spiellogik.
- **Code-Stil** nach KONZEPT-CPP-BACKEND.md Abschnitt 4 und 11: eine Klasse pro
  Datei, Funktionen kurz, Fehler als `ActionResult` statt Exceptions im
  Spielpfad, kein Template-Zauber, keine Vererbungshierarchien.
- **Heißer Pfad ohne Datenbank.** Aktion → Spielregeln → Frames verschicken →
  Snapshot in die Warteschlange. Postgres nur bei Spielstart, Rundenende,
  Spielende, Fame, Pack-Import.
- **Kein Spieler sieht fremde Hände.** Der Big Screen bekommt nur öffentliche
  Daten. Keine Spieler-IDs, Tickets oder Host-Token an fremde Clients oder ins Log.
- **Fremde Kartentexte sind nur dokumentierte Ausnahmen:** Die sechs
  Original-CSV-Sets unter `assets/cardpacks/cards-vs-humanity/` sind als
  CC BY-NC-SA 2.0 dokumentiert (nichtkommerziell, ShareAlike).
  Hinzu kommt der explizit angeforderte Prior99-Import unter
  `assets/cardpacks/prior99-fullformat-german/`, opt-in nur für Erwachsene.
  Die Prior99-Lizenz- und Übersetzerrechte sind **noch nicht abschließend
  geklärt**; siehe `docs/cardpacks/PRIOR99.md` und `ATTRIBUTION.md`.
  Die Cloud Edition unter `assets/cardpacks/cloud-edition/` ist eine
  Bearbeitung von „Cards Against the Cloud“ (Geisersoft, CC BY 4.0) plus
  eigene Karten, opt-in; siehe `docs/cardpacks/CLOUD-EDITION.md`.
  Das Downtime-Pack unter `assets/cardpacks/downtime/` bearbeitet
  „Cards Against Downtime“ (Paessler AG, 2017). Das Original hat **keine
  Lizenz**; Ivan hat entschieden, es trotzdem aufzunehmen und die Zustimmung
  nachträglich einzuholen (Issue #68, `docs/cardpacks/DOWNTIME.md`). Bei einer
  Absage fliegt es sofort raus.
  Weitere Fremdsets nur nach Prüfung; Testdaten ausschließlich
  synthetisch („Testfrage 1 ___“).
- **Performance-Budgets sind Abnahmekriterien.** Eine Änderung, die den
  Lasttest über ein Budget schiebt, ist nicht fertig.
- **Konfiguration nur über Umgebungsvariablen.** Keine Secrets im Repo,
  `.env` ist in `.gitignore`.
- **UI-Texte** über die Übersetzungstabellen (Deutsch und Englisch), nie
  hart im Markup. Gestaltung strikt nach `docs/UI-KONZEPT.md`: monochrom,
  Monospace, Linien statt Kästen, keine Farben oder Effekte.
- **Changelog nur über Fragmente.** Jeder PR, den Spieler bemerken, legt
  `changelog.d/<thema>.json` an (`type` feat/fix, `de`/`en` gleich viele Zeilen,
  keine Version). `web/changelog.js` nie ändern (nur Historie bis 1.13.0), keine
  Versionsnummer vergeben: die Version setzt der Deploy als Git-Tag
  `changelog-X.Y.Z`. Fragmente nie löschen. Reine CI-, Doku-
  oder Test-PRs bekommen das Label `changelog: keiner`. Prüfen mit
  `bin/changelog check --base origin/main`. Details:
  [docs/operations/CHANGELOG.md](docs/operations/CHANGELOG.md).
- **Kleine Commits**, Conventional Commits (`feat:`, `fix:`, `test:`,
  `docs:`, `chore:`), Nachricht auf Englisch, erklärt das Warum.
- Code und Kommentare auf Englisch, Doku für Menschen auf Deutsch.

## Definition of Done

Build ohne Warnungen, `ctest` grün, neue Logik hat Tests, betroffene
Playwright-Fälle grün, Docker-Build grün, Code ist so geschrieben, dass ihn
jemand ohne Erklärung versteht, TODO.md abgehakt, Konzept aktualisiert, wenn sich eine
Entscheidung geändert hat.
