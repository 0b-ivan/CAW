# Konzept: CAW-Server auf Android und iOS

Stand: 10.12.2026. Status: **Entwurf, nichts davon ist gebaut.** Beschlüsse
wandern vor dem ersten Code-PR in [KONZEPT-CPP-BACKEND.md](KONZEPT-CPP-BACKEND.md)
und [ROADMAP.md](ROADMAP.md).

**Belege.** Jede Aussage trägt eine Marke:

- **[Code]**: im Repo nachgesehen, mit Datei und Zeile (Stand `7629fe1`). Für
  uWebSockets/uSockets der in `server/cmake/Dependencies.cmake` gepinnte
  Commit `53e835c` (uSockets `8cd4cb6`).
- **[Doku]**: in der verlinkten Hersteller-Dokumentation gelesen.
- **[Annahme]**: nicht geprüft. Wird im Spike (Abschnitt 4) bestätigt oder
  verworfen.

## 1. Ziel

Der bestehende C++-Server läuft als Prozess **auf einem Android- oder
iOS-Gerät**. Die anderen Spieler verbinden sich im selben WLAN oder Hotspot
mit dem Browser, so wie heute mit `caw.obivan.org`. Der Host spielt auf
demselben Gerät in einer WebView.

Nicht Teil dieses Konzepts, weil es schon geht oder nichts Neues bringt:

- Server lokal auf Mac, Laptop oder Pi: geht heute mit
  `docker compose -f deploy/compose.dev.yml up`.
- Online-Modus: Das ist die bestehende Website. Solange Browser die Clients
  sind, gibt es dafür nichts zu bauen.
- Eine native UI: Die Oberfläche bleibt `web/`.

## 2. Was sich am Server ändern muss

Auf dem Handy gibt es kein Docker, kein Caddy, kein Redis und kein Postgres.
Daraus folgen diese Änderungen, mehr nicht.

| # | Thema | Befund | Änderung |
|---|---|---|---|
| A | Datenbanken im Build | libpqxx und hiredis sind `REQUIRED` [Code: `server/cmake/Dependencies.cmake:9-11`]. `caw-server` linkt `RedisStore.cpp`, `PostgresStore.cpp`, `Health.cpp` fest [Code: `server/CMakeLists.txt:42-46`]. | CMake-Option, die den Server ohne pqxx/hiredis baut. |
| B | Datenbanken zur Laufzeit | `SnapshotStore` und `HistoryStore` sind schon Interfaces [Code: `server/src/store/SnapshotStore.h:10-17`, `HistoryStore.h:12-19`], Fakes gibt es in den Tests [Code: `server/tests/store/test_persist.cpp`]. `main.cpp` erzeugt Redis- und Postgres-Store direkt [Code: `server/src/main.cpp:57-63`]. | `FileSnapshotStore` (ein JSON je Raum im App-Verzeichnis), `NullHistoryStore`. Der Datei-Snapshot ist auf iOS Pflicht, siehe 3.2. |
| C | Konfiguration | Nur Umgebungsvariablen, `DATABASE_URL` (`postgresql://`) und `REDIS_URL` (`tcp://`) sind Pflicht [Code: `server/src/config.cpp:11-14,54-55`]. | `Config` als Struct übergeben; Env-Lesen bleibt für Docker. |
| D | Prozessmodell | Stopp über Signal-Handler [Code: `main.cpp:64-65`] und ein Atomic, das der 250-ms-Tick prüft [Code: `Server.cpp`, `Server.h:34`]. `app.run()` blockiert [Code: `main.cpp:97`]. Der Loop ist thread-lokal [Code: `Server.cpp:630`]. | Einstieg `start(Config)` startet den Loop auf eigenem Thread, `stop()` setzt nur das Atomic. Ob der Loop nach `stop()` im selben Prozess sauber neu startet, ist **[Annahme]**. |
| E | Statische Dateien | Der Server registriert nur `/api`, `/ws`, `/healthz`, `/metrics`, `/internal/quiesce` [Code: `Server.cpp:134-142`]. HTML, JS, die Rewrites `/s/CODE` → `play.html` und `/s/CODE/screen` → `screen.html` macht Caddy [Code: `deploy/Caddyfile:20-46`]. | Kleiner Datei-Handler im Server mit genau diesen Rewrites, nur im Geräte-Build. |
| F | Client-Adresse | Der Server vertraut `X-Forwarded-For`, weil Caddy davorsteht [Code: `Server.cpp:113-119`]. | Ohne Proxy die Peer-Adresse nehmen, sonst fälscht jeder im WLAN seine IP für die Rate-Limits. |
| G | Health und Quiesce | `/healthz` pingt Redis und Postgres [Code: `server/src/store/Health.cpp:15-41`]. Nach einem Freeze ohne Release startet der Server sich neu, „Docker bringt ihn zurück“ [Code: `Server.h:42-43`]. | Im Geräte-Build weglassen. |
| H | Packs | `PackLibrary` liest ein Verzeichnis mit `std::filesystem` [Code: `server/src/packs/PackLibrary.cpp:84`]. Android-Assets liegen im APK und sind kein normales Verzeichnis **[Annahme]**. | Packs beim ersten Start ins App-Verzeichnis kopieren. |
| I | Client | WebSocket auf `location.host` [Code: `web/play/connection.js:61-62`], `fetch` relativ, QR aus `location.origin`. Der Client baut nach einem Abbruch selbst neu auf und fragt, ob der Raum noch existiert [Code: `web/play/main.js:83,92-100`]. | Keine Änderung, solange alle Geräte die Seiten vom Host-Server laden. |

Unverändert bleiben `game/`, `session/`, `Protocol`, `Messages` und das
Thread-Modell (Loop-Thread plus Persistenz-Thread [Code: `server/src/store/PersistQueue.h:56`]).

## 3. Plattformen

### 3.1 Build

- uSockets wählt das Eventing selbst: kqueue für `__APPLE__`, sonst epoll
  [Code: uSockets `src/libusockets.h:331-338`]. Auf iOS also kqueue, auf
  Android epoll. Dafür muss nichts portiert werden.
- Der epoll-Pfad nutzt `timerfd_create`, `eventfd` und `accept4`
  [Code: uSockets `src/eventing/epoll_kqueue.c:291,376`, `src/bsd.c:379`].
  Dass Androids Bionic-Libc alle drei auf unserem Mindest-API-Level hat, ist
  **[Annahme]**.
- Kein TLS im Server (`LIBUS_NO_SSL`) [Code: `Dependencies.cmake:53`]. Damit
  entfällt OpenSSL für die Handys.
- `-Wall -Wextra -Werror` gilt immer [Code: `server/CMakeLists.txt:19`]. Ob
  NDK-Clang und Apple-Clang damit warnungsfrei bauen, ist **[Annahme]**.
- `/proc/self/statm` für Metriken fällt ohne die Datei auf 0 zurück
  [Code: `server/src/net/Metrics.cpp:16-18`].
- Einen veröffentlichten Fall, in dem uWebSockets auf Android oder iOS läuft,
  haben wir nicht gefunden. Ob das geht, zeigt erst der Spike.

### 3.2 iOS: Ist das iPhone als Host tragfähig?

Was belegt ist:

- **Im Vordergrund wird die App nicht suspendiert** [Doku: Apple DTS,
  [Forum 757385](https://developer.apple.com/forums/thread/757385)].
- **Nach dem Wechsel in den Hintergrund** hat die App fünf Sekunden, kurz
  danach wird sie suspendiert [Doku: [Extending your app's background execution time](https://developer.apple.com/documentation/uikit/extending-your-app-s-background-execution-time)].
  `beginBackgroundTask` verlängert das, aber nur begrenzt. Wer nicht
  rechtzeitig beendet, wird beendet [Doku: ebenda].
- **Ein suspendierter Listener nimmt Verbindungen an und antwortet nicht.**
  Apple rät, ihn bei drohender Suspendierung zu schließen und danach neu zu
  öffnen [Doku: [Forum 757385](https://developer.apple.com/forums/thread/757385)].
- **Lauschen und eingehende TCP-Verbindungen brauchen keine
  Local-Network-Erlaubnis.** Erst Bonjour braucht sie [Doku:
  [TN3179](https://developer.apple.com/documentation/technotes/tn3179-understanding-local-network-privacy)].
- Einen Background-Modus für einen Spieleserver gibt es nicht. Audio oder VoIP
  vorzuschieben, wäre ein Review-Verstoß **[Annahme, aus den Background-Modes
  abgeleitet]**.

Bewertung: **Tragfähig, solange die App vorn bleibt.** Weil der Host auf
demselben iPhone in der WebView mitspielt, ist die App während der Runde
ohnehin vorn. Das Risiko ist der Wechsel in eine andere App, das
Display-Sperren und ein angenommener Anruf. Gegenmittel:

1. Auto-Lock während der Runde abschalten (`isIdleTimerDisabled`)
   **[Annahme: verhindert nur die automatische Sperre, nicht die manuelle]**.
2. Snapshot bei jeder Aktion in die Datei (Punkt B). Beim Wechsel in den
   Hintergrund Listener schließen, beim Zurückkehren Räume laden und neu
   öffnen.
3. Die Browser-Clients bauen selbst neu auf [Code: `web/play/main.js:92-100`].
   Ob sie das nach 30 Sekunden bis 5 Minuten Pause noch ohne Neuladen tun,
   ist **[Annahme]**.

Ob das in der Praxis reicht, entscheidet die Messung im Spike (S3), nicht
dieses Dokument.

### 3.3 Android

- Ein Foreground-Service hält den Prozess auch bei gesperrtem Display. Typ
  `connectedDevice` mit `FOREGROUND_SERVICE_CONNECTED_DEVICE` und einer
  Netzwerk-Berechtigung wie `CHANGE_WIFI_STATE` [Doku:
  [Foreground-Service-Typen](https://developer.android.com/develop/background-work/services/fg-service-types)].
  Ob Google Play diesen Typ für einen Spieleserver akzeptiert, ist
  **[Annahme]**, Plan B `specialUse`.
- Klartext (`http://`, `ws://`) muss die App für ihre WebView erlauben
  [Doku: [Network Security Config](https://developer.android.com/training/articles/security-config)].

### 3.4 Netz

- Der Host zeigt einen QR-Code mit IP und Port. Der Client baut Einladungen
  aus `location.origin` oder einer hinterlegten Adresse und verwirft
  Loopback-Adressen schon heute [Code: `web/play/invite.js:1-16,54`]. Die
  Host-WebView muss deshalb die LAN-IP laden, nicht `localhost`. mDNS ist
  nicht nötig.
- Die Browser der Gäste laden `http://<IP>` ohne Secure Context. Betroffen ist
  nur `navigator.clipboard`, das schon einen Fehlerpfad hat
  [Code: `web/play/main.js:542-543`], und `crypto.subtle` im Feedback
  [Code: `web/feedback.js:97-100`], das offline keinen Sinn hat.
- Gäste-WLANs mit Client-Isolation lassen Gäste den Host nicht erreichen;
  der Hotspot des Hosts funktioniert **[Annahme, Erfahrungswert]**.

### 3.5 Hülle

Vorschlag Capacitor 8 [Doku: [Ankündigung](https://ionic.io/blog/announcing-capacitor-8)]
mit einem eigenen Plugin `CawServer` (`start`, `stop`, `address`): Kotlin und
JNI auf Android, Swift und Objective-C++ auf iOS. Die WebView des Hosts lädt
`http://<LAN-IP>:<port>/` vom eigenen Server, nicht aus dem App-Bundle. Damit
bleibt alles same-origin. Dass Capacitor weniger Glue-Code braucht als zwei
nackte WebView-Apps, ist **[Annahme]**. Das klärt der Spike nicht, das klärt
die erste Plattform.

## 4. Spike: der erste Schritt

Der Spike beantwortet, ob der Server überhaupt auf den Geräten läuft. Er
läuft als CI-Workflow auf GitHub-Runnern, damit er reproduzierbar ist und auf
keinem Rechner Toolchains braucht. Das Repo ist öffentlich [Code:
GitHub-API `private: false`], dass die Runner-Minuten dafür nichts kosten und
die Linux-Images das NDK mitbringen, ist **[Annahme]**. In dieser Session
ließ sich das NDK nicht laden (Download-Host gesperrt), deshalb ist auch der
Android-Build hier **nicht** probiert.

- **S1 Build.** CMake-Option ohne Datenbanken (A, B mit Null-Stores, C, D).
  Workflow baut `arm64-v8a` mit dem NDK und `arm64` für iOS mit Xcode.
  *Ergebnis:* grün oder die genaue Fehlerliste.
- **S2 Läuft auf dem Gerät.** Minimal-App je Plattform startet den Server,
  dazu der Datei-Handler (E). Ein Laptop-Browser und zwei Handys spielen
  eine Runde, die Bot-Partie aus `tests/bots/` läuft gegen das Gerät.
  *Ergebnis:* läuft, plus Latenz und Speicher.
- **S3 iOS-Hintergrund messen.** Host wechselt 10 s, 30 s, 2 min in eine
  andere App, sperrt das Display, nimmt einen Anruf an. Gemessen wird, ob die
  Runde ohne Neuladen weiterläuft. *Ergebnis:* Tabelle in
  `docs/validation/`.

**Entscheidungspunkt nach dem Spike:** Weiter mit dem eingebetteten Server,
oder, wenn uSockets auf einer Plattform nicht läuft, nur die Netzschicht
(`net/Server.cpp`) gegen eine plattformeigene tauschen. Ein Rewrite der
Spielregeln ist keine Option, weil CLAUDE.md das ausschließt.

## 5. Arbeitspakete

Eine Aufwandsschätzung gibt es erst nach dem Spike, pro Paket, mit den
Dateien als Begründung. Vorher wäre jede Zahl geraten. Unbekannt ist vor
allem:

- ob uSockets mit NDK und Xcode ohne Änderungen baut (S1),
- wie sich iOS beim Wechsel in den Hintergrund wirklich verhält (S3),
- wie die Store-Reviews entscheiden (Abschnitt 6).

| Paket | Betroffen | Hängt ab von |
|---|---|---|
| P1 Server ohne Datenbanken | `Dependencies.cmake`, `CMakeLists.txt`, `main.cpp`, `config.*`, neue `FileSnapshotStore`, `NullHistoryStore`, Tests | nichts, Teil von S1 |
| P2 Eingebetteter Einstieg | neuer `EmbeddedServer`, `main.cpp` nutzt ihn auch | P1 |
| P3 Datei-Handler und Client-Adresse | `Server.cpp` (Routen, `clientAddress`), Tests | P1 |
| P4 Android-App | Capacitor-Projekt, Plugin, JNI, Foreground-Service, Packs kopieren, CI-Job | S1, S2 |
| P5 iOS-App | Plugin, xcframework, Listener schließen und öffnen, Idle-Timer, CI-Job | S1, S2, S3 |
| P6 Client im lokalen Modus | Startseite, Feedback und Ruhmeshalle ausblenden, `translations.js` | P4 oder P5 |
| P7 Verteilung | Store-Einträge oder Sideload, siehe Abschnitt 6 | Entscheidung Ivan |

## 6. Verteilung, Stores, Lizenzen

Für den Freundeskreis braucht es keinen Store: Android als APK. Wie weit
Googles Entwickler-Verifizierung für APKs außerhalb von Play in Deutschland
schon greift, ist nicht geprüft [Doku: [FAQ](https://developer.android.com/developer-verification/guides/faq)].
iOS ohne Store heißt TestFlight oder eigene Geräte mit Entwicklerkonto
**[Annahme]**.

Für einen Store-Eintrag gilt:

| Punkt | Lage | Folge |
|---|---|---|
| Prior99 (NSFW) | Apple verbietet explizit sexuelles Material, Guideline 1.1.4 [Doku: [Guidelines](https://developer.apple.com/app-store/review/guidelines/)]. | Nicht in eine Store-App. Website unberührt. |
| Downtime | Keine Lizenz, Zustimmung offen (Issue #68). Apple 5.2.1 verlangt Rechte an den Inhalten [Doku: ebenda]. | Nicht in eine Store-App, bis Paessler zustimmt. |
| CVH-Sets, CC BY-NC-SA 2.0 | Die Lizenz verbietet Weitergabe mit technischen Maßnahmen, die die Rechte der Empfänger einschränken [Doku: [Legalcode](https://creativecommons.org/licenses/by-nc-sa/2.0/legalcode), Wortlaut 4a vor Veröffentlichung im Original lesen]. Ob Store-DRM darunter fällt, ist **[Annahme]**. | Vor einem Store-Eintrag klären. |
| Eigene Karten | Apple 1.2 und Google verlangen bei UGC Filter, Melden, Blockieren, Kontakt [Doku: Apple Guidelines, [Google UGC](https://support.google.com/googleplay/android-developer/answer/9876937)]. Ob lokale Runden als UGC zählen, ist **[Annahme]**. | Melden/Entfernen am Tisch einplanen. |
| Kosten | Apple 99 USD pro Jahr, Google 25 USD einmalig **[Annahme, nicht auf den Herstellerseiten gelesen]**. | |

## 7. Verworfen: Browser als Host

Ivans Variante, den Server in-memory im Browser laufen zu lassen:

- Ein Browser kann keine eingehenden TCP- oder WebSocket-Verbindungen
  annehmen. Es bleibt nur WebRTC. Für WebRTC muss ein Signaling-Weg
  Angebote austauschen. Läuft der über unseren Server, ist es nicht
  offline. Ohne Server müsste jeder Gast Angebot und Antwort per QR-Code
  hin und zurück tauschen.
- Hintergrund-Tabs werden gedrosselt oder eingefroren, dasselbe Problem wie
  in 3.2, ohne Foreground-Service **[Annahme]**.
- WASM: `game/` und `session/` haben keine Sockets und keine eigenen Threads
  [Code: `server/src/game/`, `server/src/session/`] und kämen für Emscripten
  in Frage **[Annahme]**. uWebSockets und die `PersistQueue` mit eigenem
  Thread nicht.

## 8. Gründe dagegen

1. **iOS-Host hängt am Nutzerverhalten.** Wer während der Runde in eine
   andere App wechselt, unterbricht alle. Wie schlimm das ist, misst S3.
2. **Zwei weitere Build-Ziele.** Jede Server-Änderung muss danach auch mit
   NDK und Xcode bauen. Der Spike zeigt, wie viel das kostet.
3. **Store-Version wäre inhaltlich kleiner** als die Website (Abschnitt 6).
4. **Store-Konten laufen auf Ivans Namen**, mit Identitätsnachweis bei
   Google [Doku: Verifizierungs-FAQ].

## 9. Grundsätze für die Umsetzung

Es gelten [CLAUDE.md](../CLAUDE.md) und KONZEPT-CPP-BACKEND.md Abschnitt 4 und
11. Dazu:

**Architektur**

- Abhängigkeiten zeigen nach innen: `game/` ← `session/` ← `net/` ←
  Plattform. Kein `#ifdef __ANDROID__` außerhalb einer dünnen Plattformschicht.
- Ein Kern für Docker, Android und iOS. Ein Regel-Bug wird einmal behoben.
- Unterschiede stecken in Store-Implementierungen und `Config`, nicht in
  `if (offline)` quer durch den Code.
- Bestehende Regeln bleiben: ein Thread besitzt alle Sessions, JSON nur in
  `net/`, Server autoritativ, kein Spieler sieht fremde Hände.

**Clean Code**

- Namen sagen, was etwas ist: `FileSnapshotStore`, nicht `Store2`.
- Funktionen tun eine Sache und passen auf einen Bildschirm.
- Eine Klasse pro Datei. Ein Interface mit einer Ebene wie `SnapshotStore`
  ist die Obergrenze an Vererbung.
- Kein toter oder auskommentierter Code.
- Fehler sind Werte (`ActionResult`), Exceptions nur beim Start.
- Was auf Android und iOS gleich ist, gehört in den C++-Kern, nicht doppelt
  in Kotlin und Swift.
- Kommentare erklären das Warum.

**Software Engineering**

- Erst Charakterisierungstest (Bot-Partie gegen den Docker-Server), dann
  Umbau. Derselbe Test läuft danach gegen das Gerät.
- Kleine PRs gegen `main`, ein Thema, nie gestapelt.
- Spike vor Plan, Messung vor Schätzung.
- CI baut jede Plattform. Kein Merge bei rotem Plattform-Build.
- Jede Aussage im Konzept trägt eine Marke wie in diesem Dokument.

## 10. Agenten und Modelle

Ein Agent arbeitet an genau einem PR in einem eigenen Worktree. Ivan
entscheidet und merged.

| Rolle | Modell | Aufgaben |
|---|---|---|
| Architekt | Claude Opus 5.5 | Konzept fortschreiben, Schnittstellen (`Config`, Stores, Plugin-API), Spike auswerten |
| C++-Kern | Claude Opus 5.5 | P1 bis P3: Stores, CMake, Einstieg, Datei-Handler, Threading |
| Plattform | Claude Sonnet 5.5 | S1/S2, P4, P5: NDK- und Xcode-Toolchain, JNI, Swift, Foreground-Service, CI-Jobs |
| Web-Client | Claude Sonnet 5.5 | P6, Playwright-Fälle |
| Recherche | Claude Sonnet 5.5 mit Websuche | Store-Regeln und Lizenzwortlaute vor P7 erneut prüfen, mit Quellen |
| Mechanik | Claude Haiku 5.5 | Übersetzungen, Doku-Links, Formatierung, Testgerüste |
| Reviewer | Claude Opus 5.5, unabhängig | Liest nur Diff und Konzept, prüft Abschnitt 9 und die Belegmarken |

- Recherche läuft parallel. Code nur parallel, wenn verschiedene Ordner betroffen sind.
- Der Reviewer ist nie der Autor.
- Ein Agent gibt Ungeprüftes als **[Annahme]** aus, nie als Fakt.

## 11. Offene Entscheidungen für Ivan

1. Spike S1 bis S3 starten?
2. Erste Plattform: Android (Foreground-Service, weniger Risiko) oder iOS?
3. Store oder nur eigene Verteilung?
