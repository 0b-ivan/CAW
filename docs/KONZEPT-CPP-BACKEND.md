# Konzept-Erweiterung: Backend in C++

Stand: 2026-10-31 · Ersetzt in [KONZEPT.md](KONZEPT.md) die Abschnitte 5
(Architektur), 5a (nur die Umsetzungsdetails, die Budgets bleiben), 6
(Protokoll-Technik) und 10 (Betrieb) dort, wo diese Node.js voraussetzen.
Alles Übrige im Konzept gilt weiter.

## 1. Leitlinie

**Lesbarkeit und Wartbarkeit vor allem anderen.** Der Code soll in einem Jahr
von jemandem verstanden werden, der ihn nie gesehen hat. Dafür nehmen wir
bewusst in Kauf: etwas mehr Zeilen, etwas weniger Abstraktion, und keine
Absicherung gegen jeden denkbaren Angriff.

Konkret heißt „keine fancy Sachen“:

- Kein Template-Metaprogramming, keine Konzepte/CRTP/Typ-Tricks, keine eigenen
  Allokatoren, keine Coroutinen, kein Lock-free.
- Keine Vererbungshierarchien. Klassen sind konkrete Dinge (`Session`,
  `Game`, `PackLoader`); Polymorphie nur, wo ein Test einen Fake braucht.
- Keine Makros außer im Test-Framework.
- Ein Thread für das Spiel, ein Thread für die Persistenz. Keine Thread-Pools,
  keine geteilten Datenstrukturen außer einer Warteschlange.
- Lieber eine einfache Schleife als ein cleverer Algorithmus, solange die
  Budgets halten.

## 2. Warum C++ hier passt

- Die Spielregeln existieren schon als freistehendes C++17 in
  `0b-ivan/inx-4x-pro/src/apps_local/cardparty/` und laufen dort in
  Host-Tests auf dem PC. Sie werden **übernommen, nicht neu geschrieben**.
- Ein einzelner Prozess hält alle Partien im Speicher; C++ macht das schnell
  und mit wenig RAM, ohne Garbage Collector.

Der Preis, offen benannt: HTTP, JSON und Datenbank-Anbindung sind in C++
umständlicher als in Node; Bauzeiten sind länger. Deshalb macht das Backend
**nur das Nötigste**: WebSocket-Spielprotokoll, eine Handvoll JSON-Endpunkte,
Persistenz. Statische Dateien liefert Caddy aus, nicht der C++-Server.

## 3. Bausteine

| Aufgabe | Wahl | Grund |
|---|---|---|
| Sprache | C++20, nur „normale“ Sprachmittel | `std::string`, `std::vector`, `std::unordered_map`, `std::optional`, Lambdas |
| Build | CMake, eine `CMakeLists.txt` pro Ordner | Standard, jeder kennt es |
| HTTP + WebSocket | uWebSockets (+ uSockets) | ein Event-Loop-Thread, einfache Lambda-API, sehr schnell |
| JSON | nlohmann/json | am besten lesbar, Fehler sind verständlich |
| Postgres | libpqxx | Standard-C++-Client, einfache Transaktionen |
| Redis | redis-plus-plus (auf hiredis) | schlichte synchrone API |
| Tests | doctest | eine Header-Datei, `CHECK(a == b)` |
| Logging | eigener kleiner Logger (`log::info(...)` auf stdout) | Docker sammelt stdout; keine Bibliothek nötig |
| Abhängigkeiten | Debian-Pakete wo vorhanden, sonst CMake `FetchContent` mit fester Version | reproduzierbar ohne Paketmanager-Zoo |

## 4. Aufbau des Backends

```
server/
  CMakeLists.txt
  src/
    main.cpp                 Konfiguration lesen, alles verdrahten, Loop starten
    config.h / .cpp          Umgebungsvariablen → struct Config
    log.h / .cpp             log::info / log::warn / log::error
    game/                    Spielregeln aus der Firmware (siehe Abschnitt 5)
      Game.h  Table.h  Sentence.h  DeckSet.h  Categories.h  ...
    session/
      Session.h / .cpp       eine Partie: Game + Table + Sitze + Big-Screens
      SessionRegistry.h/.cpp Code → Session, Anlegen, Aufräumen
      Codes.h / .cpp         Session-Code und Tickets erzeugen
    net/
      Server.h / .cpp        uWebSockets: Routen, Verbindungen, Senden
      Protocol.h / .cpp      Live-Spiel: JSON-Befehle lesen, Zustands-Frames schreiben
      Messages.h / .cpp      Snapshots für Redis und REST-Antworten
                             (nur diese beiden Dateien fassen JSON an)
    store/
      PersistQueue.h / .cpp  Warteschlange + Persistenz-Thread
      RedisStore.h / .cpp    laufende Sessions speichern/laden
      PostgresStore.h / .cpp Spieler, Fame, Runden, Packs, Feedback, Nutzungszähler
    packs/
      PackLoader.h / .cpp    XCAWPK2 (aus der Firmware) und JSONL einlesen
  tests/
    game/ session/ net/ store/   je Ordner doctest-Dateien
```

Regeln für Dateien und Funktionen:

- Eine Klasse pro Datei, Dateiname = Klassenname.
- Funktionen bleiben unter ~40 Zeilen; wenn nicht, gibt es einen guten Grund im
  Kommentar.
- Öffentliche Methoden haben einen Satz Kommentar, *was* sie tun, wenn der
  Name es nicht schon sagt. Kommentare im Code erklären *warum*, nicht *was*.
- Fehler im Spiel: Rückgabewert `ActionResult` (Enum: `Ok`, `NotYourTurn`,
  `StaleRevision`, `Paused`, …). Keine Exceptions im Spielpfad. Exceptions nur
  beim Start (Konfiguration, DB nicht erreichbar) und dort, wo libpqxx sie
  wirft; sie werden direkt an der Aufrufstelle gefangen und geloggt.

## 5. Spielregeln aus der Firmware übernehmen

1. Die Header aus `src/apps_local/cardparty/` (Core, Table, Sessions,
   Sentence, DeckSet, Categories, SdPack, History) werden nach
   `server/src/game/` kopiert, mit Quell-Commit im Commit-Text.
2. Die zugehörigen Host-Tests aus `host-tests/cardparty/` werden mit
   übernommen und auf doctest umgestellt. **Erst wenn sie grün sind**, wird
   etwas geändert.
3. Danach nur gezielte Anpassungen für den Server, jede mit Test:
   - Feste Arrays für Namen (`char[24]`) dürfen bleiben; sie sind klar und
     schnell. Umbau auf `std::string` nur, wo es den Code lesbarer macht.
   - Zeit kommt als Parameter (`now` in Millisekunden), wie bisher.
   - `kHost` (X4) wird zum Host-Sitz bzw. Host-Token der Web-Session.
4. Was die Firmware nur wegen des X4 hat (E-Ink, SD-Karte, Hotspot,
   `HalStorage`), bleibt draußen.

### M1: interner JSON-Spielzustand

`net/Messages.cpp` speichert Game, Table und die übernommenen Sitzbindungen
in einem versionierten Snapshot (Schema 1). Enthalten sind private Hände,
anonyme Ablage mit internen Autoren, RNG, Ziehstapel-Bits, Kategorien,
Regeln, Uhren, Pause/Warten, Votes, Tickets und Revisionen. Dieser Snapshot
ist ausschließlich für interne Persistenz bestimmt und darf niemals als
öffentlicher Client-Frame verschickt oder geloggt werden.

Der Aufrufer stellt dasselbe unveränderliche Deck bereit; ein stabiler
Inhaltsfingerabdruck prüft Kartenreihenfolge, Kategorien und Pick/Draw-Werte.
Deck-Zeiger und optionale Blocker-Callbacks bleiben lokale Referenzen und
werden nicht serialisiert. Uhren speichern Restzeiten, Offline-Sitze die
verstrichene Wartezeit. Beim Laden werden sie auf den neuen monotonen
Zeitursprung bezogen; während eines Server-Neustarts steht die Spielzeit.
Ungültige oder fremde Snapshots ändern den vorhandenen Zustand nicht.

Sitz- und Ablage-Arrays (`players`, `pile`, `offline`, `seats`) haben seit
den 12 Plätzen (Issue #65) eine variable Länge von 8 bis 12, das Schema
bleibt 1. Geschrieben werden 8 Einträge, solange kein Sitz und keine Ablage
über den achten hinaus belegt ist; fehlende Einträge gelten beim Laden als
leer. Damit lädt der neue Server alle Snapshots des alten (Rollout mit
Freeze), und ein Rollback auf den alten Server verliert nur Räume, in denen
gerade mehr als 8 Spieler sitzen. Getestet mit einer Fixture, die der alte
Server geschrieben hat (`server/tests/fixtures/legacy-8-seats-snapshot.json`).

Die übernommenen numerischen Verbindungsbindungen sind in M1 lediglich
Teil des vollständigen Regelzustands. M2 muss beim echten Server-Neustart
alte Socket-Bindungen lösen und Tickets beim Resume drehen. M1 eröffnet
keine Netzwerk-Session und prüft keine Host-Token. `kHost` bezeichnet die
authentifizierte Host-Rolle unabhängig von einem Spieler-Sitz; M2 prüft den
Host-Token, bevor es die übernommenen Host-Methoden aufruft.

## 6. Ablauf im Prozess

```
            uWebSockets-Loop (Thread 1, besitzt alle Sessions)
  WS-Nachricht ─► Protocol::parse ─► Session::handle(Befehl, now)
                                         │ Game/Table ändern
                                         ├─► Frames bauen, an Sitze + Big Screens senden
                                         └─► PersistQueue::push(Snapshot)  (kopiert, kein Warten)
  Timer alle 250 ms ─► jede Session: Table::tick(now) ─► ggf. Frames + Snapshot

            Persistenz-Thread (Thread 2)
  PersistQueue ─► neuester Snapshot je Session ─► RedisStore::save
              ─► Spielstart/Rundenende/Spielende ─► PostgresStore (Fame, Runden, Tagessummen)
```

- **Nur Thread 1 fasst Sessions an.** Damit braucht die Spiellogik keine
  Locks. Thread 2 bekommt Kopien (JSON-Strings) über eine Warteschlange mit
  einem `std::mutex` und einer `std::condition_variable`. Liegen für eine
  Session mehrere Snapshots an, wird nur der neueste geschrieben.
- **Start:** Alle Sessions aus Redis laden, dann Loop starten. Handys
  verbinden sich mit ihrem Ticket neu.
- **Herunterfahren (SIGTERM):** keine neuen Verbindungen, Warteschlange
  leeren, Sockets schließen.
- **Vor einem Release (`POST /internal/quiesce`):** alle Räume einfrieren und
  warten, bis Redis jeden bestätigt hat; danach folgt SIGTERM (Abschnitt 17).
- **Hängendes Handy:** uWebSockets meldet einen vollen Sende-Puffer
  (`getBufferedAmount`); dann wird für diesen Socket nur der neueste Stand
  vorgemerkt und beim nächsten `drain` geschickt.

## 7. Schnittstellen

- `POST /api/sessions` → `{ code, hostToken }`
- `GET  /api/sessions/{code}` → existiert? Sprache, Phase (für die Startseite)
- `GET  /api/fame` → Ruhmeshalle (Namen mit Wort, Zähler, Siegersätze), aus dem Speicher
- `POST /api/fame/forget` `{"player": "<16 Hex>"}` → löscht alles zur Geräte-ID, laufende Partien zählen sie nicht mehr
- `GET  /api/packs` → alle geladenen Packs mit Titel, Sprache, Lizenz, Rechteinhaber, Quelle, Kartenzahl
- `GET  /api/version` → `{ build }`: Image-Tag aus `CAW_BUILD` (`sha-<commit>` oder
  `v1.2.0`, sonst `dev`), für Änderungsseite und Fehlerberichte
- `POST /api/feedback` → 201: Nachricht der Feedback-Seite oder aus dem Spiel
  (≡ → FEEDBACK, KARTE MELDEN), ohne Konto.
  Striktes JSON `{"kind":"bug"|"idea","text","version","browser","website"}`,
  optional `context` (≤ 2000 Zeichen `key: value`-Zeilen: Seite, Phase, Runde,
  Spielerzahl, Rolle, Packs, Viewport, Sprache, letzte Skriptfehler; nie
  Session-Code oder Namen, der Client zeigt ihn vor dem Senden). Kartenmeldung:
  `kind` `"card"` mit `card` (≤ 300 Zeichen, eine Zeile) und `reason`
  (`typo`/`grammar`/`harsh`/`other`), Text dann optional. Unterstützung:
  `kind` `"vote"` mit `issue` (Issue-Nummer als String), leerem Text, ohne
  Kontext-Pflicht; gespeichert als Zeile mit gesetztem `issue`, öffnet kein
  neues Issue und zählt nur in der Statusliste („+N“).
  Antwort `{"ok":true,"ticket":"<16 hex>"}`: zufälliges Ticket für den
  Status-Link `/feedback.html?t=<ticket>`; der Browser merkt sich die
  letzten 20 Tickets und +1 in localStorage.
  Text 10–4000 Zeichen (getrimmt, UTF-8, nur Zeilenumbruch und Tab als
  Steuerzeichen), Version ≤ 64, Browser ≤ 512 Byte, Body ≤ 40 KiB.
  `website` ist ein Honeypot: gefüllt → gleiche 201-Antwort, nichts gespeichert.
  Rate-Limit pro Adresse `RATE_LIMIT_PER_MINUTE`/1200 pro Minute (Burst 3,
  in Produktion also 3 pro Stunde; Kartenmeldungen eigener Topf: 5 sofort,
  dann 10 pro Stunde; +1 teilen sich diesen Topf),
  dazu höchstens 60 Nachrichten pro Stunde über alle Besucher. Gespeichert
  über die Persistenz-Warteschlange in Postgres (`feedback`), ohne IP und
  Geräte-ID, 180 Tage. Kein GitHub-Token auf dem Server; der Betreiber liest
  mit `bin/feedback`. Der Workflow `feedback-issues.yml` holt alle 5 Minuten (GitHub verzögert
  geplante Läufe oft um 10–20 Minuten)
  per SSH (`bin/feedback export`) neue Nachrichten, öffnet je ein **öffentliches**
  Issue (Label `bug`/`enhancement` und `feedback`) mit dem `GITHUB_TOKEN` der
  Action und schreibt die Issue-Nummer zurück (`bin/feedback mark`). Der Titel
  enthält keinen Besuchertext; Text, Version und Browser stehen in Codeblöcken,
  damit Erwähnungen, Links und HTML wirkungslos bleiben.
  Danach schreibt der Workflow die Liste der Feedback-Issues (Nummer, Art,
  Titel, offen/erledigt/abgelehnt) per SSH nach `web/feedback-status.json`
  (nicht versioniert, wie `operator.json`); die Feedback-Seite zeigt sie.
  Besuchertext erscheint dort nie: Der Titel bleibt „Feedback #n von der
  Website“, bis der Betreiber das Issue umbenennt.
  Vor der Liste holt der Workflow `bin/feedback published` (Ticket → Issue,
  Zahl der Meldungen je Issue); die Liste enthält dann `reports` je Eintrag
  und `tickets` nur für gelistete Issues. Tickets sind Lesezeichen, keine
  Geheimnisse: Sie zeigen nur auf ohnehin öffentliche Issues.
  Kartenmeldungen zu einer Karte, die schon ein offenes `card`-Issue hat,
  werden dort als Kommentar „+1 aus dem Spiel“ angehängt statt neu eröffnet.
  Grenzen des Limits ohne Konto: Es zählt pro IP-Adresse im Arbeitsspeicher
  (nie gespeichert, weg nach Neustart). Wer die Adresse wechselt (VPN,
  Mobilfunk neu verbinden), bekommt neue Versuche; Nutzer hinter derselben
  Adresse (CGNAT, WLAN) teilen sich das Limit. Die globale Obergrenze von
  60 pro Stunde begrenzt den Schaden in jedem Fall.
  Schlägt das Schreiben in Postgres fehl, hält die Warteschlange die
  Nachricht im Speicher und versucht es jede Sekunde wieder; bis das klappt,
  antwortet der Endpoint mit 503 `feedback_unavailable`, damit niemand ein
  falsches „Danke“ sieht. Ein Neustart während des Ausfalls verliert die
  wartenden Nachrichten (höchstens 100).
- `GET  /healthz` → 200, wenn Redis und Postgres erreichbar sind
- `POST /internal/quiesce` → 200, sobald alle Räume eingefroren und von Redis
  bestätigt sind; 503 sonst. Nur von Loopback, Caddy leitet `/internal` nicht weiter
- `GET  /metrics` → Prometheus-Textformat, von Hand geschrieben: Sessions,
  Sockets, Aktionen mit Latenz-Histogramm, längster Tick, Frame-Größen,
  Speicher, Rate-Limit-Treffer
- Rate-Limits pro Client-Adresse (X-Forwarded-For von Caddy): Code-Abfrage und
  Socket-Aufbau `RATE_LIMIT_PER_MINUTE` (Standard 60), Anlegen ein Zehntel;
  zu viel → 429 `rate_limited`. Im Server, weil Caddy ohne Plugin keine
  Rate-Limits kann.
- `WS   /ws/{code}` (Spieler und Host), `WS /ws/{code}/screen` (Big Screen)

Nachrichten wie in KONZEPT.md Abschnitt 6, als JSON. `Protocol.cpp` ist die
einzige Stelle, die WebSocket-JSON in Befehle umwandelt und Zustände in JSON;
sie prüft Typen und Längen und lehnt alles andere ab, auch unbekannte Felder.
`Messages.cpp` macht dasselbe für Snapshots und die REST-Antworten. Getrennt,
weil eine Datei für beides zu lang und unübersichtlich würde.

Befehle (Client → Server), alle mit `type`:

| type | Felder | Wer |
|---|---|---|
| `join` | `name`, optional `player` (Geräte-ID, 16 Hex; nur wer die Ruhmeshalle gewählt hat) | jeder (Lobby); die ID verlässt den Server nie; ohne ID keine Statistik |
| `resume` | `token` (Sitz-Ticket) | Spieler nach Reload |
| `host` | `token` (Host-Token) | macht die Verbindung zum Host |
| `submit` | `token`, `revision`, `slots` | Spieler |
| `judge` | `token`, `revision`, `index` | Juror |
| `swap` | `token`, `revision`, `index` | Spieler, 1× pro Runde |
| `pause`, `unpause`, `again` | `token` | Spieler |
| `start`, `next`, `close`, `abort`, `end`, `rematch`, `hostPause`, `hostUnpause`, `addTime`, `continueWithout` | – | Host |
| `kick` | `index` (Sitz) | Host |
| `settings` | `settings`: `rounds`, `answerSecs`, `extensionSecs`, `jurorSecs`, `autoSecs`, `rando` | Host; Runden nur in der Lobby, Werte wie auf dem X4 |
| `packs` | `packs`: 1–8 Pack-IDs | Host, nur in der Lobby; `state` nennt in Lobby und Ende die aktiven Packs mit Lizenz |
| `lock`, `unlock` | – | Host; gesperrt lehnt `join` mit `locked` ab, `state.locked` zeigt es |

Antworten (Server → Client): `welcome` (`token`, `seat`; das Ticket rotiert bei
jedem `resume`), `state` (öffentlicher Stand plus `me` mit eigener Hand),
`error` (`code`), sowie `host`, `expired`, `replaced`, `kicked`. Auf `host`
folgt sofort ein `state`, damit die Host-Seite den Tisch ohne Warten zeigt.
Nach `replaced` und `kicked` schließt der Server den Socket.

Der Big Screen verbindet sich mit `/ws/{code}/screen`. Er bekommt sofort und
nach jeder Änderung einen `screen`-Frame: derselbe öffentliche Stand wie
`state`, aber ohne `me`, also nie eine Hand oder ein Ticket. Er sendet nichts;
jede Nachricht wird mit `error` `screen_read_only` beantwortet.

## 8. Sicherheit: bewusst pragmatisch

Behalten, weil billig und wichtig:

- Server entscheidet alles; Clients schicken nur Absichten.
- Zufällige Tickets (128 Bit) pro Sitz, Host-Token; niemand sieht fremde Hände.
- Größenlimit pro Nachricht, Längenlimit für Namen.
- TLS und einfache Rate-Limits in Caddy, nicht im C++-Code.

Bewusst weggelassen bzw. später:

- Kein Hashen von Tickets in Redis (Redis ist nur intern erreichbar).
- Keine `Origin`-Prüfung, kein eigenes Rate-Limiting im Backend.
- Keine Abwehr gegen gezielte Angriffe über das hinaus, was Caddy liefert.

## 9. Frontend: genauso schlicht

- Statische Dateien: HTML, CSS, JavaScript (ES-Module), **kein Framework,
  kein Bundler, kein Build-Schritt.** Grundlage ist die vorhandene
  `CardPartyPage.html` der Firmware.
- Eine gemeinsame `style.css` (Tokens aus UI-KONZEPT.md), je Ansicht eine
  HTML-Datei und ein JS-Modul: `index`, `play`, `screen`.
- QR-Codes per kleiner, eingebundener JS-Bibliothek (eine Datei, Version
  fest im Repo).
- Caddy liefert `web/` direkt aus, mit gzip/brotli.

## 10. Docker

```
deploy/
  compose.yml          caddy, server, redis, postgres
  compose.dev.yml      server mit Debug-Build, web/ als Volume (Seite neu laden reicht)
  Caddyfile            web/ statisch, /api und /ws an server:8080
  server.Dockerfile    Stage 1: debian + cmake + Pakete → Release-Build
                       Stage 2: debian-slim + Laufzeit-Bibliotheken + Binary, non-root
```

Umgebungsvariablen wie bisher: `PUBLIC_URL`, `DATABASE_URL`, `REDIS_URL`,
`SESSION_TTL_HOURS`, `LOG_LEVEL`, zusätzlich `PORT` (Standard 8080).

## 11. Code-Stil (verbindlich)

- `clang-format` mit einer schlichten Konfiguration (Google-Basis, 100
  Zeichen); `clang-tidy` nur mit wenigen, nützlichen Checks (Bugprone,
  Modernize-Grundlagen), Warnungen als Fehler im CI.
- Namen: Klassen `PascalCase`, Funktionen und Variablen `camelCase`,
  Konstanten `kPascalCase`, Member mit `_` am Ende (`players_`).
- `auto` nur, wo der Typ rechts offensichtlich ist.
- Keine Rohzeiger mit Besitz; `std::unique_ptr` für Besitz, Referenzen für
  Zugriff.
- Includes: eigene Header zuerst, dann Bibliotheken, dann Standard.
- Jede Datei beginnt mit einem Satz, wofür sie da ist.

## 12. Auswirkungen auf Roadmap und ToDo

- M0: CMake-Gerüst, Docker, Caddy statt pnpm/Vite.
- M1: Firmware-Header + Tests übernehmen statt TypeScript-Port. Deutlich
  weniger Arbeit, geringeres Fehlerrisiko.
- M2: uWebSockets-Server, Messages, Sessions, Persistenz-Thread.
- M3/M4: statisches Frontend auf Basis der Firmware-Seite.
- Lasttest: kleines C++- oder Python-Bot-Programm, das echte Partien spielt.

## 13. Bestehender Hetzner-Server mit vorhandenem Cloudflare Tunnel

CAW läuft neben den bereits vorhandenen Anwendungen auf dem bestehenden
Hetzner-Docker-Host. Es wird **keine neue VM und kein zweiter Tunnel**
angelegt. Der vorhandene `cloudflared`-Dienst auf dem Host wird um genau
eine Route für `caw.obivan.org` ergänzt. Bereits benutzte Hostnamen,
Container, Ports und Tunnel-Routen bleiben unangetastet.

Das bestehende `deploy/compose.yml` wird für CI und lokale Entwicklung
beibehalten. Das Produktions-Override `deploy/compose.hetzner.yml` bindet
Caddy ausschließlich an `127.0.0.1:${CAW_ORIGIN_PORT:-18081}` auf dem
Host. Cloudflare Tunnel leitet `caw.obivan.org` intern an
`http://127.0.0.1:18081`; dieser Hostport ist **nicht aus dem Internet**
erreichbar. Der Port wird vor dem Start auf Kollisionen geprüft und kann
bei Bedarf über `CAW_ORIGIN_PORT` angepasst werden. Keine Host-Port-
Veröffentlichung für CAW-Server, Redis oder PostgreSQL. Die bestehende
`cloudflared`-Installation/Unit/Token wird nicht verändert; nur ihre
Published Application beziehungsweise Ingress-Regel wird ergänzt.

- Cloudflare terminiert Browser-HTTPS und WSS. Das Tunnelprotokoll verbindet
  den bestehenden Hostdienst ausgehend; die lokale Origin-Strecke ist HTTP
  über Loopback. `PUBLIC_URL=https://caw.obivan.org`; Caddy hört auf
  `:80` im eigenen Docker-Netz. Es gibt **keinen** zusätzlichen
  `cloudflared`-Compose-Dienst und keine neuen Token-Secrets im CAW-Repo.
- Die Hetzner-Firewall und die vorhandenen SSH-Zugangsregeln bleiben
  bestehen; unnötige Änderungen würden andere Anwendungen gefährden.
  Weder Port 80 noch 443 noch der CAW-Origin-Port dürfen neu als öffentlich
  erreichbare Ingress-Regeln geöffnet werden. Cloudflare Tunnel benötigt
  weiter die bereits funktionierende ausgehende Verbindung.
- `deploy/Caddyfile.hetzner` blockiert `/metrics` **ausnahmslos** als 404.
  Der Tunnel-Connector besitzt eine vertrauenswürdige lokale Quelladresse;
  eine einfache `remote_ip private_ranges`-Freigabe wäre falsch.
  Prometheus scrapt intern `server:8080/metrics`. Der öffentliche
  `CF-Connecting-IP`-Header wird für CAW-Rate-Limits in
  `X-Forwarded-For` übertragen. Externe Clients dürfen den
  Loopback-Origin nicht direkt erreichen.
- Die Cloudflare-Route muss die bestehenden Hostnamen und Ingress-Regeln
  erhalten; bei einer lokal verwalteten YAML-Konfiguration steht der
  CAW-Eintrag **vor** der abschließenden Catch-all-Regel.
  Cloudflare Access darf `/ws/*` nicht mit einer Login-Schranke blockieren.
  Für `/api/*` und `/ws/*` werden keine aggressiven Cache-Regeln gesetzt.

Vor Rollout werden mit `bin/hetzner-preflight.py` Compose-Portbindung,
geheime Umgebungsvariablen und Betreiberangaben geprüft. Danach kontrollieren
HTTPS, WSS und die öffentliche 404-Antwort auf `/metrics` das Routing.
`bin/smoke` darf **nicht auf dem Produktivserver** ausgeführt werden,
weil es absichtlich Redis/PostgreSQL neu startet.

Daten bleiben in getrennten Docker-Volumes; die bestehenden fremden
Anwendungen werden nicht in den CAW-Compose-Stack eingebunden.
Lokale Postgres-Dumps mit 14 Tagen Aufbewahrung sind kein Schutz bei
vollständigem Hostausfall. Verschlüsselte Offsite-Backups für Postgres und
Redis-AOF sowie eine Restore-Probe bleiben vor der Produktionsfreigabe
erforderlich. Ebenso rechtliche Prüfung der Karten und echte Betreiber-
angaben. Der Release-Tag `v1.0.0` wird nicht vor Live-Abnahme erzeugt.

## 14. Eigene Karten im Browser (nach M8)

Der Host kann in der Lobby über **HOST → EIGENE KARTEN** schwarze Fragekarten
und weiße Antwortkarten erstellen, ändern und löschen. Die Texte erscheinen
als zusätzliches Pack im aktuellen Spiel; keine fremden Karten werden in das
Repository geschrieben. Prompt-Lücken sind `___` (eine bis drei Lücken;
keine Lücke entspricht Pick 1); Pick 3 zieht zwei Zusatzkarten. Pro Session
sind maximal 100 Fragen und 100 Antworten mit je höchstens 300 UTF-8-Bytes
zulässig. Die bestehende CSV-Kartenvalidierung ist auch für den Editor
verbindlich.

- `GET/PUT /api/sessions/{code}/cards`: ausschließlich mit privatem
  `Authorization: Bearer <host-token>`; PUT nur in der Lobby. PUT nimmt ein
  vollständiges Dokument aus `prompts: string[]` und `answers: string[]`
  entgegen, lehnt ungültige Daten vollständig ab und aktiviert das Pack.
  Zwei leere Arrays entfernen das bisherige eigene Pack, sofern mindestens
  ein anderes spielbares Pack aktiv bleibt.
- Das Pack ist **sessionspezifisch**, nie in der globalen Packliste und nie
  für andere Sessions auswählbar. Es liegt mitsamt Kartentexten ausschließlich
  im privaten Redis-Room-Snapshot (Schema 5) und wird vor der Engine beim
  Restore wiederhergestellt. Wenn ein eigenes Pack aktiv ist, bleiben
  Rundensieger-Sätze in der Session und gehen **nicht** in die globale
  Ruhmeshalle; ansonsten könnten private Texte über Postgres öffentlich werden. Snapshot-Schema 4 bleibt lesbar.
- Der Editor kann die Karten zusätzlich als JSON exportieren bzw. importieren.
  Export/Import finden lokal im Browser statt; für dauerhafte Nutzung über
  die 24-Stunden-Session-Grenze hinaus ist die eigene JSON-Datei nötig.
- Der Server akzeptiert niemals Host-Tokens im Query-String und protokolliert
  keine Kartentexte. Während laufender Runden sind Kartenänderungen gesperrt.
- Maximal acht gemischte Packs bleiben bestehen. Beim Aktivieren eines eigenen
  Packs muss ein Platz frei sein; anderenfalls informiert die UI den Host.
  Das Format und die UI müssen ohne Framework, Build-Schritt oder Datenbank
  auf dem synchronen Spiel-Thread auskommen.

## 14a. Gemeinsamer Karteneditor (nach M9)

Angemeldete Spieler können in der Lobby einzelne Frage- oder Antwortkarten
**vorschlagen**. Der Host sieht eine private Warteschlange und entscheidet
ausdrücklich mit ANNEHMEN oder ABLEHNEN. Vorschläge sind bis zur Annahme
niemals Teil eines Kartendecks; die Spielregeln und der bestehende Host-Editor
bleiben unverändert. Kein Upload in die globale Pack-Bibliothek.

- `POST /api/sessions/{code}/proposals`: nur mit dem **aktuellen**
  Sitz-Ticket im `Authorization: Bearer`-Header und nur in der Lobby.
  Striktes JSON `{"type":"prompt"|"answer","text":"..."}`; für die
  Karte gelten dieselben UTF-8-, 300-Byte-, Steuerzeichen- und Lückenregeln
  wie im Host-Editor. Ein Host-Token ersetzt kein Sitz-Ticket.
- `GET /api/sessions/{code}/proposals` und
  `POST /api/sessions/{code}/proposals/review`: nur mit Host-Token.
  Review: `{"id":"...","approve":true|false}`. Bei Annahme fügt der
  Server die Karte dem sessionspezifischen Pack hinzu und aktiviert es wie
  beim Host-Editor; jede Deck- oder Größenverletzung lehnt **die gesamte**
  Aktion ohne Löschen des Vorschlags ab. Das Pack ist dasselbe private
  Raum-Pack wie beim Editor: nie in der Standardauswahl anderer Räume.
- Beide `POST`-Routen antworten während des Release-Freeze (Abschnitt 17)
  mit 503, wie jede andere Änderung an einem Raum.
- Pro Raum maximal 24 offene Vorschläge, maximal 3 pro Sitz. Annahme oder
  Ablehnung löscht genau den behandelten Eintrag. Ein neuer Host-Editor-Save
  löscht die Warteschlange **nicht**. Die Liste ist ausschließlich für
  den Host sichtbar und wird nicht in Public-State/Big-Screen/Fame eingebaut.
- Die Warteschlange und ihre Autoren liegen nur im privaten Redis-Room-
  Snapshot. Schema 6 nur für Räume mit offenen Vorschlägen, alle anderen
  bleiben Schema 5, damit ein Rollback auf das vorige Release sie
  wiederherstellt; Schema 4/5 weiterhin lesbar. Tickets werden niemals
  mit den Vorschlägen an Clients zurückgegeben; ausschließlich Texte und
  vorgeschlagene Anzeigenamen gehen an den Host. Nach einem Kick ist das
  bisherige Ticket ungültig, auch für Vorschläge.
- REST-Anfragen bleiben im Single-Thread-Event-Loop, mit vorhandenen
  IP-Rate-Limits und maximal 1024 Byte Body. Der Host aktualisiert die
  Vorschlagsliste auf seiner Menüseite gezielt per Button; kein Polling
  auf allen Handys und keine neuen Dienste.

## 15. Deployment nach erfolgreichem main-CI-Lauf (geplant)

Die GitHub-Actions-CI bleibt alleiniger Qualitäts-Gate. Ein separater
Workflow startet bei einem Push auf `main`, wartet aber **vor jeder
Veröffentlichung eines Images** auf die erfolgreiche vollständige
`main`-Push-CI für **exakt denselben Commit**. Die Bestätigung kommt über die GitHub-Actions-
Run-API und wird bei Zeitüberschreitung oder fehlgeschlagener CI abgelehnt.
PR-CI gilt ausdrücklich nicht als Produktionsnachweis. Ein manueller
Wiederanlauf über `workflow_dispatch` muss dieselbe grüne Push-CI für
den konkreten Commit nachweisen.

Begründung: `workflow_run` lieferte wiederholt anonyme `BuildFailed`-
Starts mit `startup_failure` vor der Job-Erstellung, obwohl die eigentliche
`main`-CI funktionierte und die Workflow-Dateien `actionlint` bestanden.
Der direkte Push-Trigger beseitigt die Abhängigkeit von diesem fehlerhaften
Dispatch-Pfad, **nicht** die Qualitäts- oder Produktionsfreigabe.

Das Image wird schon **während** der Wartezeit lokal auf dem Runner gebaut
(geändert 10.12.2026): Der Gate wartet ohnehin mehrere Minuten auf die CI,
und der anschließende Build kostete fast drei Minuten bis zum Rollout. Der
Build-Schritt hat kein Token und keinen Registry-Login; das Image verlässt
den Runner erst im Push-Schritt nach bestandenem Gate. Ein Build ohne grüne
CI wird also nur weggeworfen, nie veröffentlicht.

Der CD-Workflow baut ein immutables Server-Image
`ghcr.io/0b-ivan/caw-server:sha-<40-stelliger Git-Commit>` und überträgt
es erst nach grüner CI zum bestehenden Hetzner-Host. Kein Tag `latest`,
keine neue VM, kein zweiter Cloudflare-Tunnel. Der Host hat weiterhin
`/opt/caw` auf `main`; `web/` wird von Caddy direkt eingebunden.
GitHub Actions verbindet sich per dediziertem SSH-Schlüssel mit
fest geprüftem Hostschlüssel und sendet ein nur für diesen Lauf
gültiges GHCR-Token über die SSH-Standardeingabe. Das Docker-Login
verwendet einen kurzlebigen Docker-Konfigurationsordner, der danach
gelöscht wird. Die Secrets werden nicht ins Repo oder in `deploy/.env`
geschrieben.

Das Produktionsskript:
1. sperrt parallele Deployments mit `flock`, prüft den sauberen
   `main`-Checkout und die exakte Commit-SHA;
2. erstellt unmittelbar vorher einen Postgres-Dump im CAW-Backup-Volume
   und sichert die bisherige `deploy/.env` lokal;
3. aktualisiert `main` ausschließlich per Fast-Forward auf diesen Commit,
   setzt `CAW_VERSION=sha-<Commit>` für die reproduzierbare Imagewahl;
4. zieht ausschließlich das CAW-Server-Image und startet nur `server`
   und `caddy` mit `--no-deps --no-build` und Gesundheitsprüfung,
   also **ohne** Redis/Postgres/Backup-Dienst neu zu erstellen;
5. kontrolliert lokale Bereitschaft, öffentliches HTTPS und die
   Sperre von `/metrics`; GitHub Actions prüft anschließend WSS;
6. stellt bei einem Fehler vorherige Git-/Env-/Container-Version wieder
   her und meldet einen fehlgeschlagenen Workflow.

Das bestehende Compose-Projekt `caw`, Datenvolumes, Tunnel und andere
Anwendungen auf dem Hetzner-Host bleiben unangetastet. Niemals `down -v`
oder `bin/smoke` auf Produktion ausführen. Das lokale Postgres-Backup
ersetzt **nicht** die noch fehlende verschlüsselte externe Sicherung von
Postgres und Redis.

**Betriebsentscheidung vom 2026-11-01:** Der Betreiber verlangt die
sofortige Inbetriebnahme der automatischen technischen Deployments auf dem
bereits erreichbaren Hetzner-Host, auch wenn die externe Backup-Einrichtung
vorläufig ausgesetzt wurde. Deshalb startet der Produktions-Workflow nach
jedem `main`-Push oder bewusstem manuellem Auslösen **ohne zusätzliche
Repository-Freigabevariablen**. Der vollständige erfolgreiche CI-Lauf für
exakt den aktuellen `main`-Commit bleibt zwingend, ebenso die geschützte
GitHub-Environment `production`, der dedizierte SSH-Zugang, das frische
lokale PostgreSQL-Backup vor der Änderung, Healthchecks und Rollback.

Diese Aktivierung ist ausdrücklich **nur die technische Betriebsentscheidung**,
**keine** Feststellung rechtlicher Freigabe oder vollständiger Ausfallsicherheit.
Die Rechteklärung der Prior99-/Drittanbieter-Karten, die Prüfung realer
Betreiberangaben und die verschlüsselte externe Sicherung von PostgreSQL und
Redis-AOF sind weiterhin offen und müssen abgeschlossen werden. Der Betreiber
trägt bis dahin das bekannte Risiko, dass bei vollständigem Host- oder
Volume-Verlust sowohl Primärdaten als auch lokale Backups verloren gehen
können. Ein offizieller `v1.0.0`-Release-Tag bleibt weiterhin gesperrt.
GitHub-Environment-Required-Reviewers dürfen Deployments zusätzlich
absichtlich anhalten; wir umgehen sie nicht.

## 16. GHCR Release-Kandidat vor Freigabe des Hetzner-Deployments

Die Produktionsfreigabe und das Erstellen eines geprüften Container-Images
sind getrennte Vorgänge. Um GHCR-Zugang und SHA-Image-Publishing tatsächlich
zu prüfen, darf ein eigener Release-Kandidaten-Workflow ein Server-Image nach
GHCR übertragen, **ohne** den Hetzner-Checkout, den laufenden Compose-Stack,
die Datenbanken oder den Cloudflare-Tunnel zu verändern.

Diese begrenzte Probe läuft einmalig beim Merge der Workflow-Datei nach
\`main\` und kann anschließend manuell auf \`main\` wiederholt werden.
Vor jedem Build wird dieselbe erfolgreiche komplette \`main\`-Push-CI für
exakt den aktuellen Commit nachgewiesen wie beim echten Deployment.
Ein fehlgeschlagener, abgelaufener oder veralteter CI-Lauf blockiert den
Publish. Das Bild erhält ausschließlich \`sha-<40-stelliger Commit>\`.
Ein bestehender SHA-Tag wird nicht erneut überschrieben.

Der Probelauf benutzt das kurzlebige GitHub-Token mit \`packages: write\`
nur innerhalb des GitHub-Runners; er erhält keine Produktions-SSH-Secrets,
ändert keine GitHub-Freigabevariablen und rollt keinen Container aus.
Die Produktion bleibt bis zur ausdrücklich bestätigten rechtlichen und
betrieblichen Freigabe gesperrt, einschließlich der noch fehlenden
Offsite-Backups von PostgreSQL und Redis. Ein erfolgreicher Image-Publish
allein ist **keine** Produktionsabnahme.

## 17. Aktualisierung mit eingefrorenem Spielstand (ab 09.12.2026)

**Entscheidung:** Ein Release ersetzt den einen C++-Server per Neustart,
nachdem der laufende Server seinen Spielstand eingefroren und Redis jeden
Raum bestätigt hat. Es gibt **kein** Blue/Green mit zwei Server-Slots und
**kein** Warten auf Spiel-Leerlauf mehr.

**Begründung:** Seit M2 übersteht jede Partie einen Serverneustart. Redis hält
die Snapshots, und die Handys kommen mit ihrem Ticket zurück. Die CI prüft
das in jedem Lauf: Acht Bots verlieren in Runde 5 den Server und spielen bis
zum Endstand weiter. Der Neustart kostet die Spieler wenige Sekunden
Reconnect, aber keinen Spielstand.

- **Blue/Green (Issue #43, Draft #44)** würde genau diese Sekunden einsparen.
  Dafür bräuchte es Raum-Affinität in Caddy, Fencing gegen zwei Schreiber pro
  Raum, Drain offener Sockets und einen Rollback über zwei Slots. Das ist
  verteilte Infrastruktur für ein Partyspiel mit 3–8 Handys und verstößt gegen
  die Leitlinie in Abschnitt 1. Verworfen.
- **Das Leerlauf-Gate** (bis 03.11.2026) hat Releases über Stunden oder Tage
  zurückgestellt. Es brauchte einen halbstündlichen Wiederholungslauf und
  mehrere einmalige Betreiberausnahmen für verwaiste Partien. Seine Messwerte
  (`caw_active_games`, Sockets, Aktionszähler) sagten nicht zuverlässig, ob
  jemand spielt. Verworfen.

**Die einzige echte Lücke** beim bloßen Neustart: Der Shutdown schreibt die
Warteschlange zwar leer, bricht bei dauerhaft ausgefallenem Redis aber nach
fünf Versuchen ab, und eine Aktion zwischen dem letzten Snapshot und SIGTERM
ginge verloren. Die Quiesce-Barriere schließt diese Lücke.

### Quiesce-Barriere im Server

`POST /internal/quiesce` – nur von der Loopback-Adresse des Containers
(Peer-Adresse, nie ein Header). Caddy leitet `/internal` nicht weiter.

1. Der Spiel-Thread setzt `quiesced`. Ab dann lehnt er ab: neue Räume
   (`503 server_draining`), Kartenspeichern, WebSocket-Upgrades (503) und jede
   Spielnachricht (`error` `server_draining`). Die Uhren stehen. Auch ein
   `resume` ist eine Mutation (das Ticket rotiert) und wird abgelehnt.
2. Er legt für **jeden** Raum einen Snapshot in die Warteschlange und wartet
   mit `PersistQueue::flush(5 s)`, bis Redis jeden davon bestätigt hat, auch
   einen gerade laufenden Schreibvorgang.
3. Bestätigt: `200`. Der Stand in Redis ist jetzt der Stand, den die Spieler
   sehen. Schließt sich danach ein Socket, wird er nur ausgetragen; der Raum
   erfährt davon nichts, denn ein Disconnect lässt sonst die Tischuhr laufen.
   Nach dem Neustart starten ohnehin alle Sitze getrennt.
4. Nicht bestätigt (Redis weg, Zeitüberschreitung): Der Server taut sofort
   wieder auf und antwortet `503 snapshot_unavailable`. Der Deploy bricht ab,
   **bevor** etwas geändert wurde.
5. Eingefroren endet **nur durch einen Neustart**. Kommt binnen 60 Sekunden
   (`FREEZE_TIMEOUT_SECONDS`, nur die CI verkürzt es, damit der Test nicht eine
   Minute wartet) kein SIGTERM (Deploy abgebrochen), fährt der Server sich selbst sauber
   herunter, Docker startet ihn (`restart: unless-stopped`) mit demselben
   Image neu, und er lädt die bestätigten Räume aus Redis. Auftauen im Prozess
   wäre falsch: Die Uhren des Tischs sind absolute Zeitpunkte und wären nach
   dem Einfrieren sofort abgelaufen, obwohl niemand handeln konnte. Der
   Snapshot speichert die Restzeit relativ, der Neustart setzt sie korrekt fort.

Der Flush blockiert den Event-Loop bis zu fünf Sekunden. Das ist gewollt: Im
eingefrorenen Zustand gibt es nichts zu tun, und der Persistenz-Thread
braucht den Spiel-Thread nicht.

### Ablauf auf dem Host (`bin/deploy-hetzner`)

1. `flock`, sauberer `main`-Checkout, Commit liegt auf `main`; bereits
   installiert oder überholt → Exit 79 (unverändert).
2. Preflight, GHCR-Login über stdin, Image ziehen (berührt nichts Laufendes).
3. Postgres-Dump ins Backup-Volume.
4. **Quiesce** des laufenden Servers. Scheitert es → Exit 1, nichts geändert.
5. Fast-Forward, `CAW_VERSION` in `deploy/.env`, Preflight, `server` und
   `caddy` mit `--no-deps --no-build --wait` neu erstellen (`redis-backup`
   wurde schon vor dem Einfrieren sichergestellt). Redis, Postgres und Tunnel
   bleiben unberührt.
6. Lokale und öffentliche Health-Prüfung, `/metrics` von außen 404. Danach
   prüft GitHub Actions den vollständigen HTTPS-/WSS-Host-Test. Scheitert
   etwas davon, wird auf das vorherige Image zurückgerollt; der alte Server
   lädt dieselben Redis-Snapshots.

**Übergang:** Der bis 09.12.2026 installierte Server kennt `/internal/quiesce`
noch nicht (404). Auf Betreiberentscheid (10.12.2026) wird er trotzdem sofort
neu gestartet, ohne auf Leerlauf zu warten. Sein normaler SIGTERM-Shutdown
schreibt alle geänderten Räume nach Redis (derselbe Pfad wie der Neustart in
Runde 5 der CI); ungeschützt ist nur ein gleichzeitiger Redis-Ausfall. Ein
Zurückstellen (früher Exit 75) gibt es nicht mehr. Sobald ein Server mit
Barriere läuft, ist dieser Zweig tot und wird im nächsten Deploy-PR entfernt.

### Auslösung

Der Deploy-Workflow läuft nur bei einem Push auf `main` (nach grüner
`main`-CI für exakt diesen Commit, siehe Abschnitt 15) oder von Hand. Der
halbstündliche Zeitplan entfällt. Die Erreichbarkeit prüft ein eigener,
zustandsfreier Workflow (`probe-hetzner.yml`): stündlich HTTPS `/healthz`,
`/metrics` von außen 404 und ein WSS-Upgrade auf `/ws/probe`. Er hat keine
Secrets, keinen SSH-Zugang und legt keine Räume an.

### Grenzen

- Offene WebSockets werden getrennt. Die Clients verbinden sich mit
  Backoff (1, 2, 4, 8 s) neu; erwartbar sind 2–8 Sekunden Unterbrechung.
  Das ist ein bewusst akzeptierter Reconnect, kein unterbrechungsfreies
  Deployment.
- Ein Rollback auf ein älteres Image setzt voraus, dass es die Snapshots des
  neueren lesen kann. Snapshot-Schemata bleiben deshalb abwärtskompatibel
  (wie bisher: Schema 4 ↔ 5); ein inkompatibler Schemawechsel braucht einen
  eigenen, begründeten Plan.
- Zwischen Image-Pull und Quiesce kann ein Raum entstehen. Das ist harmlos:
  Er wird wie jeder andere eingefroren und gesichert.

### Verlauf

Die Leerlauf-Regeln vom 01.–03.11.2026 und ihre einmaligen Ausnahmen für die
Checkouts `cc02372*`, `fc59685*` und `e0990b10` sind mit diesem Abschnitt
abgelöst; ihr Wortlaut steht in der Git-Historie dieser Datei. Nachweise der
damaligen Rollouts: [validation/PRODUCTION-2026-11-02.md](validation/PRODUCTION-2026-11-02.md).
Die TTL-Kopplung von Speicher und Redis (`GETEX`, kein TTL-Verlängern beim
Lesen, Wiederholen fehlgeschlagener Snapshots) aus derselben Zeit bleibt
unverändert gültig.

## 18. Lokale Redis-Snapshot-Sicherung (Betriebsphase)

Die Redis-AOF-Persistenz bleibt maßgeblich für Neustarts; zusätzlich gibt es
tägliche lokale RDB-Kopien, damit versehentliche Datenverluste innerhalb des
bestehenden Hetzner-Hosts wiederherstellbar sind. Ein eigener kleiner
\`redis-backup\`-Compose-Dienst nutzt das **bereits vorhandene Redis-Image**
und das **bestehende \`backups\`-Volume**, ohne Zugriff auf Docker-Socket,
Postgres-Passwort oder Produktions-Volumes von Redis. Er liest über die
interne Redis-Verbindung mit \`redis-cli --rdb\` einen konsistenten
Snapshot, schreibt zuerst \`.part\`, veröffentlicht nur vollständig
übertragene Dateien atomar und löscht vollständige RDBs nach 3 Tagen (Datenschutz: Namen und eigene Karten).
Dateien enthalten private Spielzustände und sind mit \`umask 077\`
nur für den Backup-Eigentümer lesbar. Bei Fehlschlag wird nach einer
Stunde erneut versucht; ein erfolgreicher Versuch setzt den 24-h-Takt fort.

Für den Restore-Test wird eine Kopie des neuesten RDBs in einem separaten
\`redis:7-alpine\`-Container geladen, der \`--network none\`, keinen
Produktions-Volume-Mount, keinen TCP-Port und ausschließlich eine lokale
Unix-Socket-Verbindung hat. Der Test muss \`PING\` und \`DBSIZE\` bestehen;
die CI prüft zusätzlich einen synthetischen Testschlüssel. Produktive
Keys oder deren private Werte werden dabei nicht geloggt. Ein täglicher
GitHub-Actions-Check meldet veraltete oder fehlende Backups über einen
fehlgeschlagenen Workflow; Monitoring ist kein Ersatz für den Restore-Test.

Beim ersten Update wird **nur** der unabhängige Redis-Backup-Sidecar
zusätzlich gestartet, ohne Redis, PostgreSQL oder laufende Spiele
neu zu erstellen. Bei späteren Releases bleibt er erhalten. Die
bereits erfolgreichen manuellen lokalen PostgreSQL- und Redis-Restores
werden durch die CI-Sicherung ergänzt.

Diese lokalen RDBs schützen weiterhin **nicht** vor vollständigem Verlust
des Hetzner-Hosts oder gemeinsamen Volumes. Eine verschlüsselte
externe Sicherung für PostgreSQL und Redis samt externer Restore-Probe
bleibt ausdrücklich offen; die Storage Box wurde vorerst zurückgestellt.

### Backup-Worker beim Deploy

Der Deploy stellt den `redis-backup`-Worker mit
`up --no-deps --no-build redis-backup` sicher, ohne Redis, PostgreSQL oder
den Spielserver dafür neu zu erstellen. Ein bereits gesunder Worker bleibt
unverändert. Der frühere Bootstrap für Checkouts ohne Backup-Definition
(`bin/bootstrap-redis-backup`) ist entfallen: Seit 02.11.2026 enthält jeder
installierte Checkout den Worker.
