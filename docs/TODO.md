# ToDo

Quelle der Spielregeln: `0b-ivan/inx-4x-pro`, `src/apps_local/cardparty/`
(Engine: `CardPartyCore.h`, `CardPartyTable.h`, `CardPartySessions.h`,
`CardPartySentence.h`, `CardPartyDeckSet.h`, `CardPartyHistory.h`;
Handy-UI: `web/CardPartyPage.html`; Tests: `host-tests/cardparty/`).

## Vor M2 zu entscheiden

- [x] Postgres mit libpqxx gemäß vorrangigem KONZEPT-CPP-BACKEND.md
- [x] Domain: `caw.obivan.org`
- [x] Zielserver: bestehender Hetzner-Host, produktiver Docker-Compose-Stack
- [ ] Big Screen nur Anzeige oder auch Juror-Wahl per Tastatur

Prüfbelege für M0/M1: [validation/M0-M1.md](validation/M0-M1.md).

## M0 – Gerüst und Infrastruktur

- [x] Ordner `server/`, `web/`, `deploy/` wie in KONZEPT-CPP-BACKEND.md Abschnitt 4
- [x] CMake (C++20, `-Wall -Wextra -Werror`), Abhängigkeiten über Debian-Pakete bzw. `FetchContent` mit fester Version
- [x] doctest eingebunden, `ctest` läuft; `.clang-format`, `.clang-tidy` (wenige Checks), `bin/format`
- [x] `server/src/main.cpp`: Config aus Umgebung, Logger, uWebSockets mit `/healthz` und `/metrics`
- [x] `deploy/compose.yml`: caddy, server, redis (AOF, maxmemory, noeviction), postgres; Volumes; Healthchecks
- [x] `deploy/compose.dev.yml`, `.env.example`; `.env` in `.gitignore`
- [x] `deploy/server.Dockerfile` zweistufig, Laufzeit als non-root
- [x] `deploy/Caddyfile`: `web/` statisch, `/api` und `/ws` an den Server
- [x] `web/index.html` + `web/style.css` (Startseite, Tokens aus UI-KONZEPT)
- [x] GitHub Actions: Build + `ctest`, Docker-Build, Compose-Smoke (`/healthz` == 200)

## M1 – Spielregeln aus der Firmware übernehmen

- [x] Header aus `src/apps_local/cardparty/` nach `server/src/game/` kopieren (Quell-Commit im Commit-Text)
- [x] Zugehörige Host-Tests aus `host-tests/cardparty/` auf doctest umstellen und grün bekommen, **bevor** etwas geändert wird
- [x] X4-Reste entfernen (SD, HalStorage, E-Ink); `kHost` → Host-Rolle der Web-Session
- [x] Abgedeckt und getestet: Phasen, Juror-Rotation, Pick 1/2/3, Draw 2, Abwerfen, faire Rundenzahl, Uhren, Pause, 15-s-Warten, Kick, Ende, „nochmal“, Kategorien, Deck-Set (8 Packs), Siegersatz
- [x] Zustand als JSON speichern und laden (für Redis), mit Rundlauf-Test

## M2 – Echtzeit-Server und Sessions

- [x] M2-Grundlage: kryptografische 6-Zeichen-Codes, 128-Bit-Host-Tokens,
  event-loop-eigene Registry und striktes POST/GET-JSON mit CTest/Compose-Smoke
- [x] Room-Registry hält pro Code eine echte `Session` (Game, Sitze, Table);
  Aktivität verlängert die Lebensdauer
- [x] `net/Server`: WebSocket `/ws/{code}` (404 bei unbekanntem Code), Senden mit
  Backpressure (uWebSockets verwirft über 64 KB, beim `drain` wird der neueste Stand nachgeschickt)
- [x] `net/Protocol`: JSON ⇄ Befehle/Zustände, Typ- und Längenprüfung, unbekannte Typen und Felder werden abgelehnt
- [x] `session/SessionRegistry` + `Codes`: `POST /api/sessions` → Code (6 Zeichen, 31er-Alphabet) + Host-Token
- [x] `session/Session`: `join`, `resume` mit Ticket-Rotation, Übernahme durch neuen Socket, Host-Befehle, Fehlercodes
- [x] Revision pro Stand; veraltete `submit`/`judge` → Fehler + sofortiger Resync
- [x] Timer alle 250 ms → `Table::tick`
- [x] Host-Befehl `settings`: Runden (nur in der Lobby), Antwort-/Juror-Uhr, Verlängerung,
  Auto-Weiter, Rando – dieselben Auswahlwerte wie der X4; sichtbar in jedem Zustand
- [x] `store/PersistQueue` + `RedisStore`: Snapshot je Änderung (nur neuester je Raum) im
  Hintergrund-Thread, `session:{code}` mit TTL, Laden beim Start; alle Sitze starten getrennt
  und kommen per Ticket zurück. Ohne Redis läuft das Spiel weiter, nur ohne Speichern.
- [x] Graceful Shutdown bei SIGTERM/SIGINT: Sockets schließen, Warteschlange leeren, Exit 0
- [x] Bot-Programm `tests/bots/play.mjs` in der CI: 8 Bots spielen 8 Runden über Caddy,
  Reload-Sturm in Runde 3, `docker compose restart server` mitten in Runde 5, Fortsetzung
  mit den alten Tickets bis zum Endstand; keine fremde Hand in irgendeinem Frame

## M3 – Spieler- und Host-UI

- [x] Statisches HTML/CSS/JS auf Basis von `CardPartyPage.html`, Gestaltung nach `docs/UI-KONZEPT.md` (Tokens, Aufbau, Ansichten 4.1–4.10)
- [x] Start: NEUE SESSION, CODE EINGEBEN (Code wird beim Server geprüft)
- [x] Spielseite `/s/{code}` (Caddy schreibt auf `play.html` um)
- [x] Spieler: Beitreten, Hand, Pick-Reihenfolge, Abwerfen, Juror-Wahl, Auflösung, Pause, Endstand, „nochmal“
- [x] Host-Bereich: Start, Regeln, Spieler (entfernen), Pause/+Zeit, Aufdecken, Abbrechen, Ende, Rematch, Mitspielen
- [x] Teilen: URL kopieren, QR (eigener Encoder, gegen die Firmware-Bibliothek geprüft), System-Share-Dialog
- [x] Reconnect mit Ticket aus `localStorage`; klare Zustände bei abgelaufener Session, entfernt, anderer Tab
- [x] Playwright: 320/390/1280 px, Deutsch/Englisch, kein Scrollen der Seite in jeder Ansicht, Hauptaktion sichtbar
- Verschoben: Kategorien und Packs nach M5, Lobby sperren nach M7, Siegersätze der Partie im Endstand nach M6

## M4 – Big Screen

- [x] `/s/{code}/screen`: eigener Socket `/ws/{code}/screen`, `screen`-Frames ohne `me` und Hand, keine Befehle
- [x] Lobby: großer QR + URL + Code + Spieler; Antworten: Frage + Fortschritt + Uhr
- [x] Juror-Phase: alle Antworten als eingesetzte Sätze, nummeriert, anonym, ab 5 zweispaltig
- [x] Auflösung: Siegersatz hervorgehoben, Gewinner, Punktestand; Ende: Sieger-Typografie und Balken
- [x] Vollbild-Taste (blendet sich aus), Text wird eingepasst, 16:9 und 4:3 ohne Scrollen
- [x] Big-Screen-Link als QR im Menü und in der Host-Lobby (`[ BIG SCREEN ]`), für alle Geräte
- [x] Playwright: Big Screen bei 1920×1080 und 1024×768 in jeder Phase, nie ein fremder Frame
- Verschoben: Siegersätze der Partie im Ende nach M6, Lizenzzeile der Packs nach M5

## M5 – Kartenpacks

- [x] Sechs lizenzierte Cards-vs-Humanity-Original-CSV-Sets samt Attribution und SHA-256-Prüfsummen versionieren
- [x] CSV-Header `typ,text`, Typ `b`/`w`, Kartenanzahlen und UTF-8 prüfen (585 schwarze, 1179 weiße Karten)
- [x] CSV-Leser (`packs/CsvPack`) mit mehrzeiligen Feldern, Platzhalter `___` → Pick, Pick 3 → Draw 2; alle 1.764 Karten laden
- [x] `packs.json` je Quelle: Titel, Sprache, Lizenz, Rechteinhaber, Quelle sind Pflicht; Image lädt `assets/cardpacks` beim Start (`PACKS_DIR`)
- [x] Prüfungen wie in der Firmware: Format, Längen (≤ 300 Byte), UTF-8, keine Steuerzeichen, höchstens 3 Lücken, Lizenzfelder Pflicht; kaputte Packs werden übersprungen und geloggt
- [x] `GET /api/packs` (Liste für den Host); Host-Befehl `packs` in der Lobby, 1–8 Packs, gleiche Karten nur einmal
- [x] Lizenz und Rechteinhaber der aktiven Packs: Lobby und Endstand am Handy, Lobby und Ende am Big Screen
- [x] Snapshot (Schema 2) speichert die Packs; nach einem Neustart wird derselbe Stapel gebaut
- [ ] Vor öffentlicher Bereitstellung Nutzungszweck, Namensnennung und mögliche Drittbeitragsrechte final prüfen
- Verschoben: Packs als `jsonb` in Postgres nach M6 (kommt mit der Datenbankanbindung; bis dahin sind die Dateien im Image die Quelle),
  `XCAWPK2`- und JSONL-Import aus der Firmware offen (die Dateien liegen nicht im Repo), Kategorien entfallen für die CSV-Sets (Packs sind die Auswahl)
- [x] Fremde Originalkarten ausschließlich in freigegebenem Lizenz-/Quellverzeichnis; Test-Fixtures nur synthetisch
- [x] Prior99 als siebtes, explizit auszuwählendes Deck importiert
  (107 schwarze, 610 weiße Karten; 11 Quellkategorien, 717 Karten)
- [x] Prior99-Quell-Commit, GPL-/CC-Lizenzhinweise und Bearbeitungsschritte
  direkt am Pack dokumentiert, synthetischen Converter-Test ergänzt
- [x] `defaultSelected: false` im Manifest/Server unterstützt und getestet,
  damit das Erwachsenen-Deck nicht in neue Sessions gelangt
- [x] Versioniertes Prior99-Deck offline auf Inhalt/Format und im
  Docker-Smoke auf Ladefähigkeit prüfen
- [ ] Prior99-Original-, Übersetzungs- und Fanbeitragsrechte sowie eine
  redaktionelle Sichtung vor öffentlicher Bereitstellung final klären

## M6 – Persistenz und Wall of Fame

- [x] Spieler-ID pro Gerät (16 Hex, `localStorage`), Name·Wort mit den 64 Wörtern der Firmware; doppelte IDs und Wörter am Tisch werden umgangen (`assignId` der Firmware)
- [x] Runden- und Spielende nach Postgres über den Persistenz-Thread: Siege, Runden, Spiele, Siegersätze; Rando zählt nicht
- [x] Ruhmeshalle im Menü, 8 Spieler pro Seite, dazu die letzten Siegersätze; `GET /api/fame` aus einem Cache, nie aus der Datenbank im Spiel-Thread, keine Spieler-IDs
- [x] Siegersätze der Partie im Endstand am Handy und im Wechsel am Big Screen
- [x] Aufräumen bei jedem Speichern: Spieler nach 180 Tagen ohne Spiel, nur die neuesten 500 Siegersätze; keine IPs, keine Tickets in Postgres

## M7 – Performance und Härtung

- [x] Lasttest `tests/load/load.mjs` in der CI: 1 000 Sessions × (8 Spieler + Host + Big Screen), seit #65 700 × 12, echte Runden, Budgets aus KONZEPT 5a als Abbruchkriterium
- [x] Heißer Pfad gemessen und entschlackt: öffentlicher Teil einmal pro Änderung serialisiert, Pack-Credits nur in Lobby und Ende, Snapshots mit 20 ms Zeitbudget pro Tick statt nach jeder Aktion
- [x] `/metrics` echt: Sockets, Aktionen, Latenz-Histogramm, längster Tick, Frame-Größen, Speicher, Rate-Limit-Treffer
- [x] Rate-Limits im Server pro Client-Adresse (Caddy kann es ohne Plugin nicht): Code-Abfrage und Sockets 60/min, Anlegen 6/min; `RATE_LIMIT_PER_MINUTE`
- [x] Lobby sperren (Host), damit Fremde mit dem Code nicht mehr beitreten
- [x] Graceful Shutdown: Sockets schließen, alle offenen Snapshots sichern, Clients reconnecten (seit M2, jetzt mit Snapshot-Budget)

## M8 – Betrieb und Release

- [x] Caddy: Security-Header (CSP, Permissions-Policy, HSTS, kein `Server`), `/metrics` nur aus privaten Netzen, `no-cache` mit ETag für die Webdateien; TLS automatisch, sobald `CADDY_ADDRESS` eine Domain ist
- [x] Öffentlichen Cloudflare-Edge-TLS- und WSS-Test für `caw.obivan.org`
  nach Hetzner-Provisionierung bestehen (kein Origin-TLS durch Caddy)
- [x] Hetzner-Konzept auf bestehenden Server/Tunnel angepasst, Compose-
  Override mit Loopback-only-Caddy-Port und extern gesperrtem `/metrics`
- [x] Preflight- und synthetische Tunnel-Konfigurationstests in CI ergänzt
- [x] Existierenden Hetzner-Host prüfen: Docker, Compose, freier Port
  `127.0.0.1:18081`, bestehender `cloudflared`-Dienst und CAW-Start
- [x] Im bestehenden Cloudflare-Tunnel nur den Hostnamen
  `caw.obivan.org` → `http://127.0.0.1:18081` ergänzen und prüfen
- [ ] Verschlüsselte Offsite-Backups für Postgres und Redis inklusive
  Restore-Test konfigurieren; lokale 14-Tage-Dumps allein genügen nicht
- [x] Täglicher `pg_dump` (Dienst `backup`, 14 Tage), `bin/restore`; Sichern und Zurückspielen in eine frische Datenbank läuft in jeder CI
- [x] Monitoring: `deploy/monitoring/` mit Prometheus-Konfiguration und Alarmregeln (Ausfall, Bereitschaft, Latenz, blockierte Schleife, Speicher, Rate-Limit), Profil `monitoring`; `promtool` prüft sie in der CI
- [x] Seiten Lizenzen (mit den geladenen Packs), Datenschutz, Impressum; Fußzeile verlinkt sie
- [ ] Impressum mit echten Betreiberangaben (`web/operator.json`, nicht im Repo)
- [x] Lizenz für den CAW-Anwendungscode: MIT (`LICENSE`); Karten bleiben CC BY-NC-SA 2.0
- [x] Release-Workflow: Tag `v*` → Server-Image nach GHCR, GitHub-Release mit `docs/releases/<tag>.md`
- [ ] Tag `v1.0.0` setzen (nach Impressum, Zielserver und TLS-Prüfung)

## UI-Polish: Spielkarten (PR #12)

- [x] Abweichung zum strikten Flat-Look zuerst in `docs/UI-KONZEPT.md` erlauben und begrenzen
- [x] Startseiten-Logo mit echten, versetzten CSS-Karten statt flachen Buchstaben
- [x] Frage, Hand, Juror-Optionen und Auflösung im kontrastreichen Kartenstil
- [x] Big-Screen-Fragen/Antwortsätze und Auflösung im selben Stil, ohne private Hände
- [x] Browser-Regressionen für Materialität, Auswahl-ARIA und Big-Screen-Stil ergänzen
- [ ] CI-Build, `ctest`, Browser- und Lasttests für PR #12 grün bestätigen
- [x] Zweiter Durchgang nach realen Screenshots: zentrierte Fragekarten,
  Juror-Indikatoren, einspaltige Handy-Lobby und volle Hauptaktionen
- [x] Alle zugeteilten Handkarten ohne Pagination als durchgehendes scrollbareres Raster;
  Scrollposition und Auswahl bleiben beim Antippen bestehen
- [x] Playwright-Tests für die letzte Karte, die interne Scrollfläche und
  den fest sichtbaren Abgabe-Button bei 320×568, 390×844 und 1280×800
- [x] Zusätzliche Browser-Tests für Kartenseiten, persistente Auswahl und getrennte Rollen
- [x] Desktop-Anordnung am MacBook: Frage links, Karten rechts,
  Host-Einladung neben Spielerliste; eigenes responsives Layout ab 900 px
- [x] Playwright prüft nebeneinander liegende Desktop-Elemente bei 1280×800
- [ ] Visueller Desktop-Vergleich auf dem MacBook nach aktueller CSS-Revision
- [ ] Browser-Screenshots bei 320/390 px sowie 16:9/4:3 visuell gegen Mockups abnehmen

- [x] Handkartenzahl standardmäßig 7, Host-Änderung 3–10 nur in der Lobby
- [x] Protokoll, Redis-Snapshots (mit Legacy-10er-Sessions), Sprachtexte und Tests erweitert
- [ ] CI einschließlich `ctest`, Browser und Lasttests mit Hand-Einstellung grün bestätigen
- [x] Goldene Host-Krone als einzelne freigegebene Farb-Ausnahme im UI-Konzept
- [x] Öffentliche Host-Rolle an authentifizierte Spielerplätze binden (ohne Token/Hand)
- [x] Lobby auf Handy/Desktop/TV und Host-ohne-Sitz mit Krone + sichtbarem HOST-Text
- [x] Tests: mitspielender Host, nicht spielender Host, Trennung/Reauthentifizierung
- [ ] PR #12 mit Krone: Build, CTest, Browser-Screenshots und Lasttests grün bestätigen
- [x] Audit-Fix: QR und alle Einladungsaktionen bei 320 px ohne abgeschnittenes Share-Panel
- [x] Erreichbare LAN-/Tunnel-Basisadresse statt localhost im Host-QR und in Copy/Share/Big-Screen-Link
- [x] Desktop-Frage und Antwortkarten vergrößert, Juror-Karten zentriert und lesbarer
- [x] Browser-Assertions für ungültige Loopback-Adresse, korrigierten QR, Buttons und Desktop-Typografie
- [ ] Abschließenden CI-/Screenshot-Abgleich für diese UI-Korrekturen bestätigen


## UI-Polish: kurzes Intro und Öffnen-Anleitung (PR #12)

- [x] Boot-Intro auf ca. 1,7 s gekürzt, indem Shuffle und Zoom entfallen; ruhiges Bewegungstempo, Skip und Reduced Motion bleiben erhalten
- [x] `[ ANLEITUNG ]` direkt auf der Startseite: drei Schritte zum Online-Spielen (Host, Beitritt, Big Screen) ohne Netzwerk-/Servereinrichtung
- [x] DE/EN-Hilfedialog mit zwei Bereichen: SO STARTEST DU und SPIELREGELN (Juror, Pick/Draw, Punkte, Hand, Host-Einstellungen), Escape, Schließen und eigener Scrollfläche
- [x] Playwright-Checks für DE/EN-Spielregeln, fehlende Infrastruktur-Hinweise, Dialog, ruhige Intro-Dauer und 320/390/1280 px ergänzt
- [ ] Finale CI einschließlich Browser-Screenshots für diese Revision bestätigen

## M9 – Eigene Karten im Host-Editor (Feature-Branch)

- [x] Konzept und UI-Layout für sessionspezifische eigene Karten festgelegt
- [x] Host-authentifizierter REST-Endpunkt zum Laden/Speichern eigener Frage- und Antwortkarten
- [x] Gemeinsame Validierung mit CSV-Lader: UTF-8, 300 Bytes, Pick/Draw, höchstens 100 pro Art
- [x] Eigene Packs von öffentlichen/globalen Packs und anderen Spielräumen isoliert
- [x] Private Karten im versionierten Redis-Room-Snapshot; Schema-4-Kompatibilität
- [x] Host-Menü: Karten hinzufügen, bearbeiten, entfernen, speichern, JSON importieren/exportieren (DE/EN)
- [x] Synthetische C++-Unit- und Browser-Regressionstests ergänzt
- [ ] PR-CI einschließlich CTest, Browser-/Lasttest und Docker-Smoke grün bestätigen
- [ ] Nach CI echte Touch-Abnahme auf Android/iPhone und MacBook durchführen

## M10 – Gemeinsame Kartenvorschläge (Feature-Branch)

- [x] Backend: Sitz-Ticket authentifiziert Lobby-Vorschläge; Host prüft und entscheidet
- [x] Dieselbe Kartenvalidierung wie im Editor, mit Queue-Limits und Deck-Grenzen
- [x] Offene Vorschläge im Redis-Room-Snapshot (Schema 6), Schema 4/5 bleiben lesbar
- [x] Spieler-/Host-Menüs für Vorschläge und Freigabe (DE/EN, mobil)
- [x] Synthetische C++- und Browser-Tests für Rechte, Persistenz und Freigabe
- [x] CTest, Browser-, Docker- und Lasttest in GitHub-CI grün
- [x] Review (10.12.2026): angenommene Vorschläge sind privat (`defaultSelected = false`), Freeze sperrt beide Routen, Schema 6 nur mit Vorschlägen, ungespeicherte Editor- und Vorschlags-Entwürfe bleiben erhalten; doctest + Playwright
- [ ] PR-CI nach dem Merge von `main` (#47, #48) grün
- [ ] Echte Touch-Abnahme auf Android und iPhone

## CI/CD: Hetzner Auto-Deployment (2026-11-01)

- [x] Produktionskonzept: nur grüne Push-CI auf main, manuelle Wiederholung nur nach grünem SHA-Check
- [x] GHCR-Image mit vollständigem, unveränderlichem Commit-Tag
- [x] SSH-Deploy mit geprüftem Hostschlüssel und kurzlebigem GHCR-Token
- [x] Nur CAW mit Compose-Projekt caw aktualisieren; DB/Redis und Tunnel nicht neu starten
- [x] Postgres-Dump vor Änderung, Healthchecks, automatisches Git/Env/Image-Rollback
- [x] Externer WSS-Test und Rollback bei fehlgeschlagenem Handshake
- [x] Syntax- und Sicherheitschecks in der bestehenden GitHub-CI
- [x] GitHub-Actions-Workflow-Syntax mit gepinntem actionlint validieren
- [x] Deployment nach main-Push nur mit exakter grüner main-Push-CI; fehlgeschlagene,
  ausstehende oder durch neueren Commit überholte CI blockieren; Offline-Tests dafür
- [x] Deploy-Workflow auf main registriert; bei deaktivierten Freigaben bleiben Produktionsjobs übersprungen
- [x] Einrichtung und Secrets/Variablen im Hetzner-Runbook dokumentiert
- [ ] PR-CI grün prüfen und Dry-Run/Smoke auf einer Testinstanz durchführen
- [ ] Echte Betreiberangaben und Drittanbieter-Kartenrechte klären
- [x] Isolierten PostgreSQL-Restore-Test aus dem bestehenden lokalen CAW-Dump
  ergänzen, ohne Produktionsdatenbank oder Container anzutasten
- [x] Isolierte lokale Restore-Probe in CI und auf Hetzner erfolgreich: 1 Spieler, 2 Siegersätze
- [x] Redis-RDB-Snapshot manuell auf Hetzner isoliert wiederhergestellt: 13 Schlüssel
- [x] Echte GitHub-Runner-SSH-Verbindung zur Produktionsumgebung (ohne Deploy) bestanden
- [ ] Storage-Box-Offsite-Backups sind auf Betreiberwunsch vorerst zurückgestellt
- [ ] Verschlüsselte Offsite-Backups für Postgres und Redis-AOF mit Restore-Probe einrichten
- [x] GitHub-Environment production (SSH-Secrets, geprüfte known_hosts) aktiv (produktiv durchgeführter SSH-Deploy)
- [ ] CAW_PRODUCTION_APPROVED und CAW_AUTO_DEPLOY nach Abnahme bewusst aktivieren
- [x] Release-Kandidaten-Workflow zum separaten, CI-gesteuerten GHCR-SHA-Publish implementiert
- [ ] GHCR-SHA-Publish auf main erfolgreich ausführen und SHA-Image in Registry verifizieren (ohne Hetzner-Deploy)
- [x] GHCR-SHA-Image veröffentlicht; GitHub SSH und öffentliche HTTPS-/WSS-Tests nachgewiesen
- [x] Technisches Auto-Deployment nach grüner main-CI aktiviert (PR #24)
- [x] Ursache des ersten gescheiterten Deploys gefunden: altem Hetzner-Checkout fehlt bin/deploy-hetzner
- [x] Sicheren Leerlauf-Gate und regelmäßige Wiederholung für laufende Spiele implementiert
- [x] Legacy-Server: leere Redis-Lobbys und beendete Partien ohne WebSockets erlauben; laufende Matches bleiben gesperrt
- [x] Erste tatsächliche Hetzner-Aktualisierung nach Phasenprüfung und WSS-Test bestätigt (Run 41524954463)
- [x] Ersten echten Hetzner-Deploy nach neuem Idle-Gate und WSS-Test abgenommen (Run 41524954463)
- [ ] Erstes manuelles Deployment und danach Autodeploy mit externem HTTPS/WSS bestätigen

## UI-Polish: geprägtes Antwortband (2026-11-01)

- [x] Gezielte DYMO-Prägeband-Ausnahme im UI-Konzept für eingesetzte Antworten festhalten
- [x] Schwarze Kunststoffstreifen mit erhabenen hellen Buchstaben, CSS-Glanzverläufen und Material-/Reliefschatten, ohne Bilder/Webfonts
- [x] Weiße Handkarten und die Antwortliste des Jurors mit normalem Text belassen; Prägebänder nur für eingesetzte Antworten in den Fragesätzen, Auflösung und Big Screen
- [x] Zeilenumbruch durch tatsächliche Browser-Zeilenmessung: einzelne Bandstücke, feste Knick-Varianten und Reflow bei Viewport-Wechseln; synthetische Browser-Regressionstests
- [ ] PR-CI inklusive Browser-Tests, CTest, Docker-Smoke und Lasttest grün bestätigen
- [ ] Auf iPhone/Android und Big Screen mit realen langen Antworten visuell abnehmen

## UI-Polish: Referenz-Prägeband (2026-11-02)

- [x] Frühere schmale DIN-/Roboto-Condensed-Buchstaben wiederhergestellt; Gewicht 500, hauchdünne Reliefkante, kein aufdickender heller Textschatten
- [x] Textfreie Fototextur aus der Nutzerreferenz; Ausschnitt, Glanzpunkt, Knick und Bandwinkel variieren stabil je Streifen, Texte bleiben im DOM
- [x] Keine Änderung am Kartentext und keine Prägebänder auf Handkarten/Juror-Antwortliste
- [x] Browser-Regression auf gut lesbare Schriftstärke, weiße Füllung, Tracking, Reliefkante und Glanzreflexe erweitert
- [ ] Neuen PR-CI-Lauf einschließlich CTest, Browser- und Lasttest abschließen
- [ ] Auf iPhone/Android mit echten langen Antworten gegen das Referenzbild visuell abnehmen

## Betrieb: tägliche Redis-Backups (2026-11-02)

- [x] Backend-Konzept für lokale Redis-RDB-Snapshots und Restore-Audit vorab ergänzt
- [x] Separater Redis-Backup-Worker mit bestehendem Redis-Image und Backup-Volume, ohne Live-Redis-Neustart
- [x] Snapshot zunächst als partielle Datei, dann atomar veröffentlichen; 14 Tage Aufbewahrung (seit #84: 3 Tage) und stündlicher Fehler-Retry
- [x] Isolierten netzwerklosen Redis-Restore-Test mit synthetischem CI-Testschlüssel integriert
- [x] Tägliche GitHub-Actions-Prüfung auf aktuelle Redis-Backups mit Restore und Workflow-Fehlerstatus erstellt
- [ ] Vollständige PR-CI einschließlich CTest, Compose, Browser, Lasttest und Restore erfolgreich abschließen
- [ ] Nach Merge die erste echte Redis-Sicherung und den isolierten Restore auf Hetzner nachweisen
- [ ] Verschlüsselte externe Redis-/PostgreSQL-Sicherungen samt Restore-Probe nachholen (vorerst ausgesetzt)

## Betrieb: Redis-Backup ohne Spielserver-Neustart (2026-11-02)

- [x] Backend-Konzept aktualisiert: Backup-Worker darf vor dem Spiel-Leerlauf-Gate gestartet werden
- [x] Idempotenten, gesperrten Legacy-Bootstrap ausschließlich für `redis-backup` implementiert
- [x] Restore-Audit unterstützt das vorübergehende ältere Hetzner-Compose-Checkout ohne Datenverlust
- [x] Automatischen Bootstrap vor regulärem Game-Idle-Deploy verdrahtet und Sicherheitsregression ergänzt
- [x] PR-/Main-CI und ersten produktiven Snapshot mit isoliertem Restore nachgewiesen (Runs 41524954436, 41524954463)
- [ ] Offsite-Backups weiterhin ausstehend (Storage Box vorerst zurückgestellt)

## Betrieb: einmaliges Upgrade mit zwei verlassenen Altpartien (2026-11-02)

- [x] Betreiberbestätigung und strikte Ausnahme im C++-Backend-Konzept festgehalten
- [x] Legacy-Phasenprüfung für höchstens zwei verlassene Spiele nur auf dem bekannten Alt-Checkout erweitert
- [x] Gesundes Redis-Backup und erfolgreichen isolierten Restore vor der Ausnahme vorgeschrieben
- [x] Regressionen: ohne Override gesperrt, maximal zwei erlaubt, mehr als zwei gesperrt, Key-Anzahl muss stimmen
- [x] PR-/Main-CI einschließlich CTest, Browser/Lasttest und Compose-Smoke bestätigt (Runs 41523873980, 41524954436)
- [x] Produktiven Backup-Worker, aktuellen RDB-Restore und ersten Server-Rollout anhand der GitHub-Actions-Logs nachgewiesen (Run 41524954463)

## Betrieb: Redis-Raumzählung beim sicheren Legacy-Upgrade (2026-11-02)

- [x] Reale Produktionsabweichung nach isoliertem Redis-Restore im Backend-Konzept dokumentiert
- [x] Nur bei genau zwei persistierten aktiven Partien geringere Redis-Raumanzahl als Live-Metrik erlauben
- [x] Abbruch bei verlorener aktiver Partie, zusätzlichen Keys und ungültigen Snapshots testen
- [x] Vollständige PR-/Main-CI grün bestätigt (Runs 41523873980, 41524954436)
- [x] Produktiven Serverwechsel, öffentlichen WSS-Test und erhaltene Redis-Spielstände nachgewiesen (Run 41524954463)

## Betrieb: ausdrücklich erzwungener Erst-Rollout bei nicht persistierten Altpartien (2026-11-02)

- [x] Betreiberfreigabe für verlorene, nicht persistierte Alt-Spielstände im Backend-Konzept dokumentieren
- [x] Ausschließlich auf `fc59685` bei zwei aktiven Metrik-Partien und null WebSockets erlauben
- [x] Redis-Backup, isolierten Restore und wiederholte Prüfung vor dem Neustart beibehalten
- [x] Vorhandene Redis-Snapshots und PostgreSQL unverändert lassen, keinerlei Löschbefehle
- [x] Regressionen für 0–2 persistierte Altpartien und fehlerhafte Redis-Daten ergänzen
- [x] PR-/Main-CI vollständig grün und tatsächlichen Hetzner-Rollout nachgewiesen (Runs 41523873980, 41524954436, 41524954463)
- [x] Öffentlichen HTTPS- und WSS-Test nach dem Rollout nachgewiesen (Runs 41524954463, 41529164100, 41533685057)

## Betrieb: Altserver-Sonderfreigaben nach erfolgreichem Rollout entfernen (2026-11-02)

- [x] Produktiv-Release `dcb97c4c` und zwei unveränderte, erfolgreiche halbstündliche Kontrollen dokumentieren
- [x] Einmalige Force-Deploy-Pfade `cc02372*` und `fc59685*` aus dem Deploy-Skript entfernen
- [x] Veraltete Ausnahmen in der Redis-Leerlaufprüfung abschalten, fehlende Snapshots wieder strikt ablehnen
- [x] Negative Tests für verworfene Overrides und normale Sperre bei aktiven Partien ergänzen
- [x] Neue PR-/Main-CI erfolgreich (Runs 41537307137, 41538205718); anschließender Deploy schützt aktive Partie (Run 41538205293)
- [ ] Verschlüsselte Offsite-Sicherung und reale mobile Touch-Abnahme bleiben separat offen

## Betrieb: klarer Deploy-Status und sicherer Rollback (2026-11-03)

- [x] Produktionsbefund dokumentiert: sechs planmäßige Prüfungen melden eine aktive Partie ohne WebSockets; `f01d90c7` noch nicht ausgerollt
- [x] Konzept um eindeutige Ergebnisse `deployed`, `unchanged`, `deferred` ergänzt
- [x] Eigenen No-op-Rückgabecode für bereits installierte/neuer bereitgestellte Version implementiert
- [x] Automatischen Rollback auf Deploys begrenzt, bei denen derselbe Lauf Container tatsächlich aktualisiert hat
- [x] GitHub-Actions-Zusammenfassung für alle drei Fälle hinzugefügt; bei Defer nur öffentliche HTTPS-Readiness ohne Erstellen einer Testsitzung
- [x] Regressionschecks für alle Ausgänge und den Rollback-Gate ergänzt
- [x] ~~PR-/Main-CI und den produktiven Defer/No-op-Pfad bestätigen~~ – abgelöst: Produktion läuft `384ad6c`; Releases frieren seit 09.12.2026 ein statt auf Leerlauf zu warten
- [x] ~~Release `f01d90c7` bzw. den dann aktuellen `main`-SHA bei echtem Spiel-Leerlauf ausliefern (kein erzwungener Spielabbruch)~~ – abgelöst: Produktion läuft `384ad6c`; Releases frieren seit 09.12.2026 ein statt auf Leerlauf zu warten

## Betrieb: Offline-Partien nicht mehr als laufende Spiele blockieren (2026-11-03)

- [x] Fehlklassifikation nachgewiesen: `caw_active_games=1` bei null Sockets meint unfertige Phase, nicht aktive Spieler
- [x] Backend-Konzept vor Implementierung um datenbewahrende Offline-Room-Regel ergänzt
- [x] Prüfen, dass alle unfertigen In-Memory-Partien mit gültiger Phase in Redis gespeichert sind
- [x] Redis-Backup-Health und isolierten RDB-Restore vor einem Offline-Game-Deployment verpflichtend machen
- [x] Drei Leerlaufkontrollen, stabiler Aktionszähler und 60 Sekunden zusätzliche Ruhezeit
- [x] Regressionen für gültige Offline-Partien, fehlende/defekte Snapshots, veränderte Aktivität und weiterhin offene Sockets ergänzt
- [x] ~~Vollständige PR-/Main-CI und produktiven Rollout von aktuellem `main` nachweisen~~ – abgelöst: Produktion läuft `384ad6c`; Releases frieren seit 09.12.2026 ein statt auf Leerlauf zu warten
- [x] ~~Nach Deployment öffentliche HTTPS-/WSS- und Wiederholungsprüfung nachweisen~~ – abgelöst: Produktion läuft `384ad6c`; Releases frieren seit 09.12.2026 ein statt auf Leerlauf zu warten

## Betrieb: halbstündliche WSS-Checks ohne neue Spielräume (2026-11-03)

- [x] Produktions-Checks nach `05986a4d` bestätigen: siebenmal kein Restart, Backup gesund, HTTPS/WSS grün
- [x] Zustandsfreie WSS-Probe konzipiert, registriert und rate-limitiert
- [x] Separates WSS-Probe-Skript für bereits installierte Releases ohne `POST /api/sessions`
- [x] Vollständigen Host-/State-Test bei echten Deployments weiterhin vorgeschrieben
- [x] CI testet WSS-Upgrade über Compose und unveränderten `caw_sessions`-Zähler
- [x] Regressionstests für Probe-Route, Deploy-Entscheidung und Rollback-Gate ergänzt
- [x] ~~PR-/Main-CI grün und ersten produktiven No-op mit neuer WSS-Probe bestätigen~~ – abgelöst: Produktion läuft `384ad6c`; Releases frieren seit 09.12.2026 ein statt auf Leerlauf zu warten

## Mobile UI: Dialogfokus und Touch-Bedienung (2026-11-03)

- [x] UI-Konzept um modales Spielmenü, Fokusfalle und Fokus-Rückgabe erweitert
- [x] Spieloberfläche bei geöffnetem Menü für Tastatur und Screenreader inert gesetzt
- [x] Menü mit `role=dialog`, `aria-modal` und übersetztem Titel ausgezeichnet
- [x] Fokus und Scrollposition beim Server-Live-Update erhalten; Editor-Caret bleibt erhalten
- [x] Browser-Regression für Tab/Shift+Tab, Escape, Live-Join und Editor-Reconnect ergänzt
- [x] Spieltest verwendet Touch-Emulation bei Android- und iPhone-großen Viewports
- [ ] PR-/Main-CI, CTest, Playwright und produktiven Deploy verifizieren
- [ ] Echte Android-Chrome- und iPhone-Safari-Abnahme auf Hardware durchführen

## Betrieb: Raum-TTL bleibt mit Redis konsistent (Issue #40, 2026-11-03)

- [x] Befund aus Deploy 41601420535: eine unfertige In-Memory-Partie, aber kein aktiver Redis-Snapshot; sicher zurückgestellt
- [x] Backend-Konzept um dauerhaft gekoppelte In-Memory-/Redis-TTL ergänzt
- [x] Read-only-Lookups und WebSocket-Upgrades verlängern keine ungesicherte Partie mehr
- [x] Neue Snapshots verlängern die In-Memory-TTL im selben Arbeitsschritt wie die Persistenzübergabe
- [x] Wiederherstellung erneuert die Redis-TTL atomar per GETEX (Redis 7)
- [x] Doctest für schreibfreie Lookups, Ablauf und erneute Speicherung
- [x] Compose-CI: künstlich kurzlebiger Redis-Raum erhält beim Serverneustart volle TTL zurück
- [ ] Vollständige PR-/main-CI und Produktiv-Deploy nach den Sicherheitssperren prüfen
- [x] ~~Bereits vor dem Fix ungesicherte aktive Räume nur nach separater Betreiberfreigabe rekonstruieren oder auslaufen lassen~~ – abgelöst: Produktion läuft `384ad6c`; Releases frieren seit 09.12.2026 ein statt auf Leerlauf zu warten

## Betrieb: einmaliger Betreiber-Rollout trotz einer RAM-Altsession (03.11.2026)

- [x] Betreiberfreigabe: exakt eine bekannte verwaiste, nicht persistierte Altpartie darf verloren gehen
- [x] Nur beim alten Produktions-SHA `e0990b10c7138e087ec52b30901249a5a6a98d49` und genau einer unfertigen Partie zulassen
- [x] Null WebSockets, unveränderte Aktionen, drei Checks und isolierten Redis-Restore weiterhin verlangen
- [x] Redis-Sitzungen und PostgreSQL unverändert lassen; vor Serverwechsel PostgreSQL-Dump
- [x] Prüfmodus für ausschließlich inaktive gültige Redis-Snapshots mit Negativtests ergänzen
- [x] ~~Vollständige PR- und exakte main-CI grün; automatischen echten Hetzner-Rollout und WSS nachweisen~~ – abgelöst: Produktion läuft `384ad6c`; Releases frieren seit 09.12.2026 ein statt auf Leerlauf zu warten
- [x] Sonderfreigabe `e0990b10` aus `bin/deploy-hetzner` entfernt (09.12.2026); geplante No-op-Läufe entfallen ganz

## Betrieb: Blue/Green statt wiederholter No-op-Deploys – verworfen (09.12.2026)

Begründung in KONZEPT-CPP-BACKEND.md Abschnitt 17: Zwei Server-Slots mit
Raum-Affinität, Fencing und Drain sparen nur einige Sekunden Reconnect, die der
Neustart mit Redis-Snapshots und Tickets ohnehin übersteht. Draft #44 wird
nicht gemergt; die Flush-Barriere daraus ist übernommen.

## Betrieb: Release per Freeze und Neustart (09.12.2026)

- [x] Konzept: Blue/Green und Leerlauf-Gate verworfen, Freeze-Neustart begründet (Abschnitt 17)
- [x] `PersistQueue::flush`: wartet auch auf den laufenden Schreibvorgang, scheitert dauerhaft, sobald der Shutdown Snapshots verworfen hat; doctest
- [x] `POST /internal/quiesce` nur von Loopback: neue Räume, Karten, Upgrades, Spielnachrichten und Uhren gesperrt, alle Räume von Redis bestätigt; bei Redis-Fehler sofort wieder offen, sonst endet der Freeze nur per Neustart (ohne SIGTERM nach 60 s selbst)
- [x] `bin/deploy-hetzner`: Freeze nach Image-Pull und Postgres-Dump, vor jeder Änderung; der alte Server ohne Route wird auf Betreiberentscheid ohne Warten per SIGTERM neu gestartet, kein Zurückstellen mehr
- [x] Halbstündlichen Deploy-Schedule und Backup-Bootstrap entfernt; eigener zustandsfreier `probe-hetzner.yml` (stündlich, ohne Secrets)
- [x] Leerlauf-/Offline-Prüfskripte und ihre Tests entfernt; Verhaltenstests für den Freeze-Pfad mit Fake-Docker
- [x] CI: Freeze nur aus dem Container (Caddy ≠ 200, Nachbarcontainer 403), danach `503` bis zum Neustart; Bot-Match mit Freeze + Neustart in Runde 5
- [x] DE/EN-Hinweis `server_draining` am Handy
- [x] Review #47: Disconnects lassen im Freeze die Tischuhr nicht laufen; kein Auftauen im Prozess, weil die absoluten Deadlines sonst sofort ablaufen
- [x] Lokal: CTest 20/20, Lint, actionlint, Bot-Match, Selbst-Neustart nach 60 s, Lasttest 500 Räume ohne Abweichung zu `main`
- [ ] PR-CI vollständig grün (inkl. 1 000-Räume-Lasttest und Browser)
- [ ] Erster Produktiv-Rollout (alter Server ohne Route, SIGTERM-Neustart) mit HTTPS-/WSS-Test nachweisen
- [ ] Zweiter Rollout mit offener Partie auf echten Handys: Reconnect-Dauer messen, Spielstand erhalten
- [ ] Danach den Übergangszweig (HTTP 404) aus `bin/deploy-hetzner` entfernen

## Version, Änderungen und Feedback (10.12.2026)

- [x] `web/changelog.js`: Änderungen DE/EN, neuester Eintrag ist die Version in der Fußzeile; Seite `/changelog.html`
- [x] `GET /api/version` aus `CAW_BUILD` (Compose setzt es aus `CAW_VERSION`, also `sha-<commit>`); doctest für Config und JSON
- [x] `/feedback.html` öffnet GitHub-Issue-Formulare `bug_report.yml` (Label `bug`) und `feature_request.yml` (Label `enhancement`), vorausgefüllt mit Version, Build, Browser; Blanko-Issues aus
- [x] Datenschutztext um FEEDBACK/GitHub ergänzt
- [x] Lokal: CTest 20/20, Landing-Browsertest 320/390/1280 inkl. Änderungen und Feedback (gegen Mock-API)
- [ ] PR-CI vollständig grün (Compose, echter `/api/version`)
- [ ] Nach dem Rollout: Build auf caw.obivan.org/changelog.html prüfen, je ein Test-Issue über beide Formulare

## Feedback ohne GitHub-Konto (10.12.2026)

- [x] `/feedback.html`: Formular (Fehler/Idee, Text, Zähler) statt Links auf GitHub-Issue-Formulare
- [x] `POST /api/feedback` → Persistenz-Warteschlange → Postgres-Tabelle `feedback` (180 Tage, ohne IP/Geräte-ID)
- [x] Missbrauchsschutz: Rate-Limit pro Adresse, globale Obergrenze 60/h, Längen- und Zeichenregeln, Honeypot
- [x] `bin/feedback` zum Lesen und Löschen; Datenschutztext und Changelog 1.3.0
- [x] doctest für `readFeedback` und die Warteschlange; CI prüft Endpoint, Honeypot, 400/429 und Postgres; Browsertest schickt das Formular ab
- [x] Ivans Entscheidung: zusätzlich öffentliche Issues. Workflow `feedback-issues.yml` (alle 5 min, SSH, `bin/feedback export`/`mark`), Text nur in Codeblöcken; Unittest `tests/test_feedback_issues.py`
- [ ] PR-CI vollständig grün
- [x] Nach dem Rollout: Testnachricht kam als Issue #56 an (Verzögerung lag am Cron-Intervall)
- [x] Postgres-Ausfall: fehlgeschlagenes Feedback wird wiederholt, neue Nachrichten bekommen 503 statt „Danke“

## Feedback: Liste und Limit pro Anschluss (10.12.2026)

- [x] Workflow schreibt Titel und Status der Feedback-Issues nach `web/feedback-status.json`; Feedback-Seite zeigt OFFEN/ERLEDIGT
- [x] Limit pro Adresse 3 pro Stunde (vorher etwa 18), globale Obergrenze bleibt 60/h
- [ ] Nach dem Rollout: Liste auf caw.obivan.org/feedback.html prüfen, Issue #56 sinnvoll umbenennen

## Feedback im Spiel und Karten melden (10.12.2026)

- [x] Kontext automatisch (Phase, Runde, Spieler, Rolle, Packs, Viewport, letzte JS-Fehler), ohne Code und Namen, vor dem Senden sichtbar
- [x] ≡ → FEEDBACK und ≡ → KARTE MELDEN (Tippfehler, Grammatik, zu krass, anderes) im Spiel
- [x] Issues: `[Karte] Grund: Feedback #n aus dem Spiel`, Label `card`; Kontext im Codeblock
- [x] Playwright: Meldungen aus dem Spiel ohne Session-Code und Namen
- [x] Duplikat-Vorschläge mit +1 und anonymer Status-Link (eigener PR)

## Feedback: +1 und Status-Link (10.12.2026)

- [x] `kind: vote` mit `issue`; Antwort mit zufälligem Ticket, Spalte `ticket`
- [x] `bin/feedback published`; Statusliste mit `reports` und `tickets`
- [x] Feedback-Seite: ähnliche offene Einträge beim Tippen mit `[ +1 ]`, Status-Link, DEINE MELDUNGEN, `?t=`
- [x] Im Spiel: `[ STATUS ANSEHEN ]` nach dem Senden
- [x] Doppelte Kartenmeldung: Kommentar am offenen Issue statt neuem Issue
- [x] Bewusst nicht: im Spiel keine +1-Vorschläge für Fehler/Ideen (bewusst: zu wenig Platz im Menü); nur auf der Website

## CI/CD: schnellere Pipeline (10.12.2026)

Gemessen (Runs vom 09.12.2026): CI 7:03 min, Push bis Produktion 10:50 min.

- [x] ~~Buildx mit Layer-Cache im GitHub-Actions-Cache~~ wieder entfernt: Export in den Cache plus Laden in Docker kostete ~60 s pro Lauf, gespart wurden höchstens ~40 s, weil fast jeder Commit `server/` ändert
- [x] `cmake --build --parallel` statt `-j 2` (Runner hat 4 Kerne)
- [x] Browser-Test mit dem vorinstallierten Google Chrome (`CAW_CHROME_PATH`) statt Chromium-Download plus apt
- [x] `FREEZE_TIMEOUT_SECONDS` (Standard 60), CI nutzt 15 s; Freeze-Clock-Test wartet Timeout + 5 s statt fest 65 s
- [x] Deploy baut das Image parallel zum CI-Gate, Push nach GHCR erst nach grüner CI
- [x] Gemessen nach #49 (`main`, e784af48): CI 6:57 min (Tests −80 s, Build durch Cache-Export +60 s), Push bis Produktion 8:06 min statt 10:50
- [ ] Nach Entfernen des Layer-Caches erneut messen (Ziel CI ≈ 5:00, Push bis Produktion ≈ 6:15)

## AWS-Modus (10.12.2026)

- [x] Manifest-Feld `awsMode`, Deck nur aus diesen Packs, Schalter im Pack-Menü
- [x] Schwarze Karten aus anderen Packs untermischen (`mix-<id>`, Filter, max. 25 %), doctest
- [x] Marke im Modus: `C/A/WS` mit SVG-Smile statt Bild (Ivans Wunsch)
- [x] Smile auf der Fragekarte, Juror-Krone, Lade-Spinner, GEWONNEN-Banner (nur Deutsch)
- [x] Kartenrand doppelt und Joker-Smile wie Ivans `card-back.png`/`joker.png`
- [x] Mischtest von Hand, Ergebnis in `docs/cardpacks/AWS-MODUS.md`
- [x] Cloud-Edition-Pack mit `"awsMode": true` ins Repo (eigener PR)
- [x] Playwright-Fall für den Schalter, sobald das Cloud-Pack im Repo liegt

## Joker-Karten (10.12.2026)

- [x] Joker-Liste pro Pack als optionale Datei (`"jokers"` in `packs.json`), CSV bleibt `typ,text`
- [x] Regel: Gewinn mit Joker = 1 + `kJokerBonus` (1) Punkte, ein Bonus pro Runde; doctest im Kern, in der Pack-Bibliothek und in der Session
- [x] Frame-Protokoll: `me.jokers` (pro Handkarte), `plays[].jokers` und `jokerBonus` nur bei der Auflösung
- [x] Goldrahmen auf Hand, Vorschau und Auflösung (UI-KONZEPT Abschnitt 13), Anleitung DE/EN
- [x] Joker-Liste für die Cloud Edition, sobald das Pack im Repo liegt
- [x] Downtime-Pack (Paessler, ohne Lizenz) im Stil der Cloud Edition, opt-in, Joker, `awsMode`
- [ ] Zustimmung von Paessler nachträglich einholen (Issue #68); bei Absage Pack entfernen
- [ ] PR-CI vollständig grün (Compose, Playwright)

## Feedback im Spiel: Optik (10.12.2026)

- [x] Eine Spalte mit Beschriftungen, Zeichenzähler, „+ WAS MITGESCHICKT WIRD“ als Aufklapper zwischen Linien
- [x] Hinweis: öffentlich erst nach Freigabe (seit #74); `[ ABSCHICKEN ]` zeigt „WIRD GESENDET …“
- [x] „‹ ZURÜCK“ mit Pfeil links auf allen Menüseiten
- [x] `/feedback.html`: Hinweis und Listen OFFEN/ERLEDIGT zum Aufklappen

## Datenschutz-Restpunkte (#84, 10.12.2026)

- [x] S3: 30 Tage nach dem Schließen entfernt der Workflow Kontext, Version und Browser aus dem Issue (`feedback-issues.py expire`)
- [x] S4: ZURÜCKZIEHEN mit dem Status-Link (`POST /api/feedback/withdraw`); Workflow leert und schließt das Issue, Statusliste nennt Tickets nur als SHA-256
- [x] S6: Redis-Backups 3 statt 14 Tage
- [x] Issue mit Label `betrieb`, solange Feedback auf Freigabe wartet oder ein zurückgezogenes Issue gelöscht werden muss
- [ ] Nach dem Rollout: einmal selbst zurückziehen und prüfen, dass das Issue im nächsten Lauf leer und geschlossen ist

## Bis zu 12 Spieler (Issue #65, 10.12.2026)

- [x] `kPlayers = 12`, `kPileMax = kPlayers` (elf Antworten plus Rando); erster Juror und Stimmen über Sitz 8 hinaus korrigiert
- [x] Redis-Snapshots: 8-Platz-Snapshots laden (Fixture vom alten Server), bis 8 Spieler bleibt das alte Format für Rollbacks
- [x] Mindestdeck nach Sitzenden (war schon so), Start-Fehler `deck_too_small` mit Text
- [x] Handy: Listen ab 9 Spielern zweispaltig; Big Screen: ab 9 Antworten nur Antworten in drei Spalten, Endstand zweispaltig
- [x] `tests/bots/play.mjs` mit 12 Bots und dem 13. als `session_full`, `web/tests/twelve.cjs`
- [x] Lastbudget 700 × 12 (KONZEPT 5a, Entscheidung Ivan)
- [x] `web/tests/twelve.cjs` in der CI nach `play.cjs`
- [ ] Juror-Uhr mit der Spielerzahl skalieren (eigenes Ticket)

## Anonyme Nutzungszahlen (22.12.2026)

- [x] Tagessummen `daily_usage` (gestartete und beendete Partien, Mitspieler) über den Persistenz-Thread, ohne jede Kennung
- [x] `bin/usage`, Abschnitt in BETRIEB.md, Datenschutztext DE/EN, doctest und CI-Prüfung nach der Bot-Partie
