# Konzept: CAW als App mit Offline-Modus

Stand: 10.12.2026. Status: **Entwurf zur Entscheidung, nichts davon ist gebaut.**
Dieses Dokument ändert keine bestehende Entscheidung. Was hier beschlossen wird,
wandert vor dem ersten Code-PR in [KONZEPT-CPP-BACKEND.md](KONZEPT-CPP-BACKEND.md)
und [ROADMAP.md](ROADMAP.md).

## 1. Kurzfassung

Die Idee ist machbar, aber nicht so, wie sie zuerst klingt. Ehrlich bewertet:

1. **Der Online-Modus in einer App bringt fast nichts.** CAW läuft heute schon
   in jedem Handy-Browser. Eine App, die nur die Website zeigt, ist bei Apple
   ein Ablehnungsgrund (Guideline 4.2, „repackaged website“) und kostet
   Pflege, ohne dass Spieler etwas gewinnen.
2. **Der Offline-Modus ist der einzige echte Mehrwert** und technisch gut
   erreichbar, weil der Server klein ist (rund 7.000 Zeilen C++) und die
   Datenbanken schon hinter Interfaces stecken.
3. **Der größte Haken ist iOS als Host.** iOS hält einen lauschenden Server
   nicht am Leben, sobald der Host das Display sperrt oder die App wechselt.
   Dafür gibt es keinen erlaubten Background-Modus. Android kann das mit
   einem Foreground-Service.
4. **Der zweitgrößte Haken sind die Stores, nicht der Code.** NSFW-Pack,
   ungeklärte Rechte (Prior99, Downtime), die Anti-DRM-Klausel von
   CC BY-NC-SA 2.0 und die UGC-Pflichten für eigene Karten.
5. **Der billigste Offline-Modus braucht gar keine App:** Der Server läuft
   ohne Redis und Postgres als eine Datei auf Laptop oder Raspberry Pi, alle
   spielen im Browser. Das ist Meilenstein 1 und für jede spätere App ohnehin
   Pflicht.

**Empfehlung:** Erst den Server ohne Datenbanken lauffähig machen (M1, M2).
Danach entscheiden, ob Android als Host-App kommt. iOS nur als Host mit
„App bleibt offen“, oder gar nicht als Host. Den Browser-Host aus Abschnitt 4.4
nicht bauen.

## 2. Ziel und Nicht-Ziele

**Ziel:** Eine Runde ohne Internet spielen. Ein Gerät ist Host, 3 bis 11
weitere verbinden sich im selben WLAN oder Hotspot, im Idealfall ohne App
über den Browser und einen QR-Code.

**Nicht-Ziele:**

- Kein zweiter Client. Die bestehende Web-Oberfläche in `web/` bleibt die
  einzige UI, auch in der App.
- Keine zweite Implementierung der Spielregeln (CLAUDE.md: „Spielregeln nicht
  neu erfinden“).
- Kein Abgleich zwischen Offline- und Online-Partien (Ruhmeshalle, Feedback,
  Changelog bleiben online).

## 3. Was der Code heute mitbringt

Geprüft am Stand `7629fe1` (main).

| Thema | Befund | Folge |
|---|---|---|
| Datenbanken | `SnapshotStore` (`store/SnapshotStore.h`) und `HistoryStore` (`store/HistoryStore.h`) sind schon Interfaces, Fakes gibt es in `tests/store/test_persist.cpp`. `SessionRegistry` kennt keinen Store, `Server` nur die `PersistQueue`. | In-Memory- oder Datei-Store ist klein. |
| Harte Bindungen | `main.cpp` erzeugt `RedisStore` und `PostgresStore` direkt; `config.cpp` verlangt `postgresql://` und `redis://`; `Health.cpp` pingt beide, ohne sie ist `/healthz` immer 503; `Dependencies.cmake` macht libpqxx und hiredis zur Pflicht. | Das ist die eigentliche Umbauarbeit, wenige hundert Zeilen. |
| Bibliothek | `caw_play` (Protocol, Session, Registry, PersistQueue, Packs) ist schon frei von Redis/Postgres. Ein `caw-server` ohne Datenbanken gibt es nicht. | Neues CMake-Ziel `caw_server_core` ohne pqxx/hiredis. |
| Prozessmodell | Stopp über `std::atomic<bool>`, den der 250-ms-Tick prüft (`Server.cpp`); `app.run()` blockiert; Konfiguration nur aus Umgebungsvariablen; `/internal/quiesce` setzt auf „Docker startet neu“. | Für die App: `start(Config)` auf eigenem Thread, `stop()` setzt nur das Flag. Quiesce abschaltbar. |
| Statische Dateien | Der Server liefert **keine** HTML/JS aus. Das macht Caddy, inklusive der Rewrites `/s/CODE` → `play.html` und `/s/CODE/screen` → `screen.html` und der CSP. | Der Offline-Server braucht einen kleinen Datei-Handler mit genau diesen Rewrites. |
| Web-Client | WebSocket auf `location.host`, alle `fetch` relativ, Raumcode aus `location.pathname`, QR aus `location.origin`. Kein Service Worker, keine Cookies. | Läuft unverändert, **wenn** alle Geräte die Seite vom Host-Server laden. Aus `file://` oder `capacitor://localhost` läuft er nicht. |
| Secure Context | `http://192.168.x.x` ist kein Secure Context. Betroffen: `crypto.subtle` in `feedback.js` (offline ohnehin aus) und `navigator.clipboard` in `play/main.js` (hat schon einen Fehlerpfad). | Unkritisch. |
| Ticket bei IP-Wechsel | Tickets und Host-Token liegen in `localStorage` je Origin. Wechselt die LAN-IP des Hosts, ist das Wiedereinsteigen weg. | Hinnehmen oder festen Port plus Hinweis „Host-WLAN nicht wechseln“. |
| Abhängigkeiten | uWebSockets/uSockets per FetchContent, ohne SSL, dazu zlib und Threads. Eventing-Backend nach uSockets-Standard (epoll auf Linux/Android, kqueue auf Darwin; **nicht geprüft**). `-Werror` gilt immer. | Ein Probebuild mit NDK und Xcode ist der erste ehrliche Test. Bekannte Produktiv-Nutzer von uWS auf Handys haben wir nicht gefunden. |
| Packs | `PackLibrary` liest ein Verzeichnis (`std::filesystem`). Android-Assets liegen im APK und sind kein Dateisystem. | Beim ersten Start in den App-Speicher entpacken. |
| Rate-Limiter | Schlüssel ist die Client-IP aus `X-Forwarded-For`, weil Caddy davorsteht. | Ohne Proxy die Peer-Adresse nehmen, sonst kann jeder im WLAN fälschen. |

Größen zur Einordnung: Spielregeln `game/` ca. 2.250 Zeilen, `session/`
ca. 1.280, `net/` ca. 2.370, `packs/` ca. 650, `store/` ca. 700, Web-JS
ca. 3.900.

## 4. Optionen für den Offline-Host

### 4.1 Server ohne Datenbanken auf Laptop oder Pi („caw-local“)

Ein Binary, `IN_MEMORY=1` bzw. eigene Config, Snapshot optional als Datei,
liefert `web/` selbst aus. Spieler öffnen `http://<IP>:8080`, QR-Code auf dem
Big Screen.

- **Pro:** Kleinster Umbau, null Store-Fragen, keine Plattform-Hürden, nutzt
  den Big Screen sinnvoll, ist Grundlage für alles andere.
- **Contra:** Jemand muss einen Laptop mitbringen. Für „wir sitzen in der
  Hütte ohne Netz“ trotzdem oft realistisch.

### 4.2 App-Hülle mit eingebettetem C++-Server (empfohlene App-Variante)

Capacitor 8 (aktuell, Swift Package Manager als iOS-Standard) als Hülle, ein
eigenes kleines Plugin startet und stoppt den C++-Kern:

- **Android:** CMake mit NDK, JNI-Brücke (`start`, `stop`, `port`), Kotlin-Plugin,
  Foreground-Service Typ `connectedDevice` (Plan B `specialUse`), WifiLock.
- **iOS:** xcframework aus demselben CMake, Objective-C++- oder Swift-C++-Brücke,
  `isIdleTimerDisabled`, kein Hintergrundbetrieb.
- **Die WebView des Hosts lädt `http://<LAN-IP>:<port>/`** vom eigenen Server,
  nicht aus dem App-Bundle. Damit ist alles same-origin, der Client bleibt
  unverändert, Gäste ohne App bekommen dieselben Seiten.
- **Online-Modus:** Die Hülle öffnet `https://caw.obivan.org`. Das ist die
  Website im Rahmen und allein kein Grund für eine App (siehe 1.1).

Warum Capacitor und nicht nackte WebViews: ein gemeinsames Plugin-Gerüst,
Build-Tooling für beide Plattformen, weniger eigener Glue-Code. React Native
und Flutter bringen nur etwas, wenn die UI nativ neu gebaut würde, das ist
ein Nicht-Ziel. Tauri 2 Mobile ist für iOS nach den Berichten, die wir
gefunden haben, nicht robust genug und schiebt noch Rust-FFI dazwischen
(Stand der Quellen veraltet, **unsicher**).

### 4.3 Server-Rewrite in Kotlin/Swift/TypeScript

Abgelehnt. Rund 4.000 bis 5.000 Zeilen Regeln, Session und Protokoll pro
Sprache neu, dazu je Plattform ein eigener HTTP/WebSocket-Server. Zwei
Rewrites heißen dreifache Pflege der Regeln und widersprechen CLAUDE.md.
Einziger Fall, in dem ein Rewrite gewinnt: wenn der NDK- oder iOS-Build von
uWebSockets nachweislich nicht zum Laufen kommt. Dann zuerst prüfen, ob nur
die Netzschicht (`net/Server.cpp`) gegen eine plattformeigene ersetzt werden
kann, während `game/`, `session/` und `Protocol` bleiben.

### 4.4 Browser-Host: Server lebt in-memory im Browser

Ivans Idee: Ein Browser-Tab ist der Server, die anderen verbinden sich dorthin.

- **Ein Browser kann keine eingehenden Verbindungen annehmen.** Kein Port,
  kein WebSocket-Server. Der einzige Weg ist WebRTC (DataChannel), Host-Tab zu
  jedem Gast.
- **WebRTC braucht Signaling.** Irgendwer muss SDP-Angebot und -Antwort
  austauschen. Mit unserem Server als Signaling-Stelle ist das **nicht
  offline**, nur „Spiellogik beim Host“. Ohne Server bleibt nur Abtippen bzw.
  QR-Code hin und zurück pro Gast: für 11 Gäste unbrauchbar.
- **Auch im LAN unsicher:** Browser verbergen lokale IPs hinter
  mDNS-Kandidaten (`xxxx.local`), deren Auflösung auf Android-Chrome nicht
  verlässlich ist (**unsicher, nicht getestet**). Öffentliche STUN/TURN-Server
  brauchen Internet und wären ein neuer Dritter für die Datenschutzerklärung.
- **Host-Tab im Hintergrund:** Chrome drosselt Hintergrund-Tabs, iOS Safari
  friert sie ein. Das ist dasselbe Problem wie bei iOS als App-Host, nur
  schlimmer, weil es keinen Foreground-Service gibt.
- **WASM-Wiederverwendung:** Teilweise möglich. `game/` (header-only),
  `session/` und `Protocol.cpp` mit nlohmann/json sollten sich mit Emscripten
  bauen lassen, weil sie ohne Threads und ohne Sockets auskommen (**nicht
  geprüft**). uWebSockets, `Server.cpp` und die `PersistQueue` (eigener
  Thread) nicht. Man bräuchte also eine zweite Transportschicht in JS, die
  DataChannel-Nachrichten in `Protocol` steckt.

**Urteil:** Aufwand ähnlich wie die Android-App (Abschnitt 7), aber weder
offline noch stabil. Der einzige echte Nutzen wäre, den Hetzner-Server
abzuschalten, und das ist nicht das Ziel. Nicht bauen. Wenn die Frage später
„Server-Kosten sparen“ heißt, neu bewerten.

### 4.5 Alternativen zum WLAN

Apple Multipeer Connectivity gibt es nur auf Apple-Geräten, Google Nearby
Connections praktisch nur auf Android, Wi-Fi Aware zwischen iOS 26 und
Android ist nicht belegt. Für gemischte Runden bleibt WLAN oder Hotspot mit
TCP/WebSocket der einzige robuste Weg.

## 5. Plattformhürden

### iOS

- **Local Network Permission:** Nur lauschen und eingehende TCP-Verbindungen
  annehmen braucht **keine** Erlaubnis (Apple TN3179). Erlaubnispflichtig wird
  es mit Bonjour (Werbung, Suche). Wer Bonjour nutzt, braucht
  `NSLocalNetworkUsageDescription` und `NSBonjourServices` (`_caw._tcp`).
  Verkehr aus WKWebView und Safari ist ausgenommen. Erster Netzwerkzugriff im
  Hintergrund wird stumm verweigert. Der Simulator testet das nicht.
- **Hintergrund:** Kein legitimer Background-Mode für einen Spieleserver.
  Audio oder VoIP vorschieben ist ein Review-Verstoß. Gegenmittel:
  Bildschirm wach halten, klare Ansage „Host-App offen lassen“, Snapshot bei
  jedem Zug auf Platte, damit nach dem Zurückkehren alle wieder einsteigen.
- **Klartext:** Die Host-WebView lädt `http://<LAN-IP>`. Dafür
  `NSAllowsLocalNetworking` in der ATS-Konfiguration (**im Probebuild prüfen**).

### Android

- **Foreground-Service** mit Benachrichtigung, Typ `connectedDevice` plus
  `FOREGROUND_SERVICE_CONNECTED_DEVICE` und `CHANGE_WIFI_STATE`. Ob das Play-
  Review für einen Spieleserver akzeptiert, ist offen; Plan B `specialUse` mit
  Begründung. `dataSync` ist inhaltlich falsch und zeitlich begrenzt.
- **Klartext:** `network_security_config` kennt keine Subnetz-Wildcards, also
  `usesCleartextTraffic` für die App.
- **Discovery:** NsdManager ist je Hersteller unterschiedlich zuverlässig.

### Netz allgemein

- **QR-Code mit IP und Port ist die Discovery.** mDNS ist nur ein späteres
  Extra. `.local`-Namen lösen Android-Browser nicht zuverlässig auf.
- **Hotspot des Hosts** funktioniert in der Regel (Host ist Gateway).
  Gäste-WLANs mit Client-Isolation funktionieren nicht; die App muss das
  erkennen und sagen („Gäste erreichen dich nicht, nimm den Hotspot“).
- **Browser-Gäste** laufen ohne Secure Context: kein Service Worker, keine
  Clipboard-API, kein Wake Lock. Der Code nutzt nichts davon zwingend.

## 6. Stores, Lizenzen, Inhalte

Hier liegt das größere Risiko. Keine Rechtsberatung, aber die Lage ist klar
genug, um zu planen.

| Punkt | Lage | Folge für die App |
|---|---|---|
| NSFW / Prior99 | Apple 1.1.4 verbietet explizit sexuelles Material. Google erlaubt sexuelle Inhalte nur sehr eingeschränkt. Dazu GPL-Claim des Konverters (App Store und GPL vertragen sich nach dem VLC-Fall 2011 schlecht) und ungeklärte Übersetzerrechte. | **Nicht ins Bundle, nicht in der App freischalten.** Die Online-Entscheidung vom 10.12.2026 (Pack bleibt auf der Website) ist davon unberührt. |
| Downtime (Paessler) | Keine Lizenz, Zustimmung offen (Issue #68). Apple 5.2.1 verlangt Rechte an allen Inhalten. | Nicht in die App, bis Paessler zustimmt. |
| CVH-Sets (CC BY-NC-SA 2.0) | NC passt zu einer kostenlosen App ohne Werbung, Spenden und Käufe. Die 2.0-Lizenz verbietet aber die Weitergabe mit technischen Maßnahmen, die die Rechte der Empfänger einschränken; das reibt sich mit Store-DRM und Store-AGB (**Wortlaut in Abschnitt 4a vor Veröffentlichung im Original lesen**). | Größtes Rechtsrisiko für die Kernkarten. Mindestens: Karten zusätzlich DRM-frei als Download anbieten, Lizenzseite in der App. Sauberer: Packs nicht ins Bundle, sondern beim ersten Start vom eigenen Server laden. |
| Cloud Edition (CC BY 4.0) | Unkritisch mit Namensnennung und Änderungshinweis. | Kann ins Bundle. |
| Eigene Karten (UGC) | Apple 1.2 und Google-UGC-Policy verlangen Filter, Melden, Blockieren, Kontakt und Nutzungsbedingungen. Ob rein lokale Runden als UGC zählen, ist offen. | Melden und Blockieren am Tisch bauen (Host kann eine Karte und einen Spieler entfernen), Nutzungsbedingungen beim ersten Start, Kontakt im Store. |
| Altersfreigabe | Apple 13+/16+/18+ seit iOS 26, Google über IARC. | Realistisch 16+ oder 18+. Icon und Screenshots müssen trotzdem 4+-tauglich sein (Apple 2.3.8). |
| Konten und Identität | Apple 99 USD pro Jahr, Google 25 USD einmalig plus amtlicher Ausweis; neue private Google-Konten brauchen einen Closed Test mit 12 Testern über 14 Tage. Google verlangt die Entwickler-Verifizierung auch für Apps außerhalb von Play auf zertifizierten Geräten, seit 30.09.2026 zuerst in einzelnen Ländern, später weltweit (Zeitplan für Deutschland **nicht geprüft**). Hobby-Stufe: bis 50 Geräte ohne Ausweis. | Hobby-Stufe reicht für den Freundeskreis und spart den Store komplett. |
| Adresse im Store | Apple und Google fragen den Trader-Status ab (Google bis 01.02.2027). Nicht-Trader müssen keine Adresse zeigen; Privatperson ohne Einnahmen ist plausibel Nicht-Trader. | Passt zur Impressum-Linie ohne Privatadresse. Keine Werbung, keine Käufe, keine Spenden in der App, sonst kippt das und NC gleich mit. |

## 7. Aufwand

Personentage (PT) für Ivan mit Agenten, inklusive Tests, Review und
Dokumentation. Die Spannen sind breit, weil der NDK- und iOS-Build von
uWebSockets ungeprüft ist. Wartezeiten der Stores sind nicht eingerechnet.

| Meilenstein | PT |
|---|---|
| M1 Server-Kern ohne Datenbanken | 3–5 |
| M2 caw-local (Laptop/Pi) | 1–2 |
| M3 Probebuilds NDK und iOS (Spike) | 2–4 |
| M4 Android-Host-App | 6–10 |
| M5 Client: Moduswahl, Online-Funktionen offline ausblenden | 2–4 |
| M6 iOS-Host-App | 6–10 |
| M7 Store-Reife (UGC, Pack-Auswahl, Lizenzen, Altersfreigabe, Datenschutz, Review-Runden) | 5–15 |
| **Summe** | **25–50 PT** |

Nebenbei gearbeitet sind das zwei bis vier Monate. Danach laufende Kosten:
99 USD pro Jahr, jährliche Pflicht-Updates (Android `targetSdk`, Xcode-Version),
Review-Runden bei jeder Änderung. **M1 und M2 allein liefern Offline-Spielen
für rund eine Woche Aufwand.** Alles danach kostet etwa das Fünffache für den
Komfort „kein Laptop nötig“.

## 8. Gründe dagegen

Bewusst gesammelt, damit die Entscheidung nicht nur auf der Idee beruht:

1. **Der Haupt-Use-Case ist schon gelöst.** Wer Internet hat, spielt im Browser.
   Eine Party ganz ohne Mobilfunk ist selten.
2. **iOS-Host ist halbgar.** Wer kurz WhatsApp öffnet, legt die Runde lahm.
   In einer Gruppe mit nur iPhones bleibt dann nur der Laptop.
3. **Store-Version wäre eine andere, zahmere CAW.** Ohne Prior99 und Downtime,
   mit Melden-Funktion, mit DRM-Frage bei den Kernkarten. Zwei Inhaltsstände
   müssen gepflegt und erklärt werden.
4. **Pflege verdoppelt sich.** Zwei Toolchains, zwei Stores, Review-Zyklen
   statt „Merge, Deploy, fertig“. Der heutige Changelog- und Deploy-Fluss passt
   nicht auf Store-Releases.
5. **Ivan wird mit Ausweis registrierter Entwickler** bei Apple und Google.
   Bisher ist CAW eine private Seite ohne Privatadresse.

Was trotzdem dafür spricht: M1 und M2 sind billig, nützlich und verbauen
nichts. Die Entscheidung über M4 und später fällt erst mit echten Zahlen aus
dem Spike M3.

## 9. Meilensteine

Jeder Meilenstein ist ein oder mehrere kleine PRs gegen `main`, nie gestapelt.
Jeder endet mit einem Nachweis, nicht mit „sollte gehen“.

- **M1 Server-Kern ohne Datenbanken.** `InMemorySnapshotStore`,
  `NullHistoryStore` (bzw. Datei-Snapshot), `Config` als Struct statt nur
  Umgebung, `Health` ohne Datenbanken „ok“, CMake-Ziel ohne pqxx/hiredis,
  Peer-Adresse statt `X-Forwarded-For` im lokalen Modus, Quiesce aus.
  *Nachweis:* ctest grün, Bot-Partie (`tests/bots/`) gegen den Server ohne
  Redis/Postgres, Lasttest-Budgets unverändert.
- **M2 caw-local.** Datei-Handler für `web/` mit den Caddy-Rewrites und der CSP,
  Packs aus lokalem Ordner, QR mit LAN-IP. *Nachweis:* Playwright `play.cjs`
  gegen caw-local, eine echte Runde mit drei Handys im Heim-WLAN.
- **M3 Spike Mobile-Builds.** Wegwerf-Branch: `caw_server_core` mit NDK und
  Xcode bauen, auf je einem echten Gerät starten, ein Browser im selben WLAN
  verbindet sich. *Nachweis:* Kurzbericht in `docs/validation/`.
  **Entscheidungspunkt:** weiter mit 4.2 oder abbrechen bzw. Netzschicht
  tauschen (4.3).
- **M4 Android-Host-App.** Capacitor-Hülle, Plugin `CawServer`
  (start/stop/port/addresses), Foreground-Service, Packs aus Assets entpacken,
  QR, Hinweis bei Client-Isolation. Verteilung zuerst als APK in der
  Hobby-Stufe. *Nachweis:* Runde mit 6 gemischten Geräten über Android-Hotspot,
  Host sperrt 5 Minuten das Display, Runde läuft weiter.
- **M5 Client.** Startseite mit „Online spielen“ / „Lokal hosten“, Online-
  Funktionen (Feedback, Ruhmeshalle, Changelog) im lokalen Modus ausblenden,
  Texte über `translations.js`, Gestaltung nach UI-KONZEPT.md.
- **M6 iOS-Host-App.** xcframework, Swift-Plugin, Idle-Timer aus, Snapshot auf
  Platte, Rückkehr-Test. *Nachweis:* Host wechselt 30 Sekunden in eine andere
  App, alle steigen danach ohne Neuladen wieder ein.
- **M7 Store-Reife.** Nur wenn nach M4/M6 gewollt. Pack-Auswahl der App,
  Melden/Entfernen am Tisch, Nutzungsbedingungen, Datenschutzerklärung für die
  App, Altersfreigabe, Closed Test bei Google.

## 10. Grundsätze für die Umsetzung

Es gelten [CLAUDE.md](../CLAUDE.md) und KONZEPT-CPP-BACKEND.md Abschnitt 4 und
11. Für dieses Vorhaben kommt dazu:

**Architektur**

- **Abhängigkeiten zeigen nach innen.** `game/` ← `session/` ← `net/` ←
  Plattform. Spielregeln und Sessions kennen weder Android noch iOS noch
  Datenbanken. Kein `#ifdef __ANDROID__` außerhalb einer dünnen
  Plattformschicht.
- **Ein Kern, mehrere Hüllen.** Docker-Server, caw-local, Android und iOS
  bauen denselben `caw_server_core`. Ein Bug in den Regeln wird einmal
  behoben.
- **Ränder austauschen, nicht verzweigen.** Unterschiede zwischen online und
  lokal stecken in Store-Implementierungen und `Config`, nicht in
  `if (offline)` quer durch den Code.
- **Bestehende Regeln bleiben:** ein Thread besitzt alle Sessions, JSON nur in
  `net/`, Server autoritativ, kein Spieler sieht fremde Hände.

**Clean Code**

- Namen sagen, was etwas ist: `InMemorySnapshotStore`, nicht `Store2`.
- Funktionen tun eine Sache und passen auf einen Bildschirm.
- Eine Klasse pro Datei, keine Vererbungshierarchien; ein Interface mit
  einer Ebene, wie `SnapshotStore`, ist die Obergrenze.
- Keine toten Pfade und auskommentierten Code; was weg kann, wird gelöscht.
- Fehler sind Werte (`ActionResult`), Exceptions nur beim Start.
- Kein Copy-Paste zwischen Android und iOS: was gleich ist, gehört in den
  C++-Kern oder ins gemeinsame JS.
- Kommentare erklären das Warum, nicht das Was.

**Software Engineering**

- **Erst Test, dann Umbau.** Vor M1 eine Bot-Partie als Charakterisierungstest,
  die vorher und nachher gleich grün ist.
- **Kleine PRs, ein Thema, nie gestapelt.** Ein PR ist in einer Sitzung
  reviewbar.
- **Spike vor Plan.** Unbekanntes (NDK, iOS) wird mit Wegwerfcode geprüft,
  bevor Meilensteine darauf bauen.
- **CI baut jede Plattform.** Android mit NDK auf Linux-Runner, iOS auf
  macOS-Runner (Repo ist öffentlich, die Minuten sind frei). Kein Merge, wenn
  ein Plattform-Build rot ist.
- **Messbar fertig.** Jeder Meilenstein nennt seinen Nachweis (Abschnitt 9);
  Performance-Budgets aus KONZEPT.md gelten weiter.
- **Entscheidungen zuerst ins Konzept,** dann in den Code.

## 11. Agenten und Modelle

Arbeitsteilung für die Umsetzung. Ein Agent arbeitet an genau einem PR in
einem eigenen Worktree. Ivan entscheidet und merged.

| Rolle | Modell | Aufgaben |
|---|---|---|
| Architekt | Claude Opus 5.5 | Konzept fortschreiben, Schnittstellen festlegen (`Config`, Stores, Plugin-API), Meilensteine schneiden, Spike-Ergebnisse bewerten |
| C++-Kern | Claude Opus 5.5 | M1, M2: Store-Implementierungen, CMake-Ziele, Datei-Handler, Threading-Fragen |
| Plattform Android / iOS | Claude Sonnet 5.5 | NDK- und Xcode-Toolchain, JNI- und Swift-Brücke, Foreground-Service, Capacitor-Plugin, CI-Jobs |
| Web-Client | Claude Sonnet 5.5 | M5: Moduswahl, Ausblenden der Online-Funktionen, Playwright-Fälle |
| Recherche und Compliance | Claude Sonnet 5.5 mit Websuche | Store-Regeln, Lizenzwortlaute, Plattform-Änderungen vor M7 erneut prüfen |
| Mechanik | Claude Haiku 5.5 | Übersetzungen DE/EN, Changelog-Fragmente, Doku-Links, Formatierung, einfache Testgerüste |
| Reviewer | Claude Opus 5.5, unabhängig | Liest nur den Diff und das Konzept, nicht den Verlauf des Autors; prüft Regeln aus Abschnitt 10 |

Regeln für die Agentenarbeit:

- Recherche-Aufgaben laufen parallel, Code-Aufgaben nur parallel, wenn sie
  unterschiedliche Ordner anfassen.
- Der Reviewer ist nie derselbe Agent wie der Autor.
- Kein Agent merged, kein Agent ändert Konzept-Entscheidungen ohne Ivan.
- Modellwahl nach Risiko, nicht nach Gewohnheit: Wo ein Fehler Spielregeln
  oder Threading bricht, das stärkste Modell; wo er nur Text betrifft, das
  günstigste.

## 12. Offene Entscheidungen für Ivan

1. M1 und M2 freigeben? (Empfehlung: ja.)
2. Ist iOS als Host mit „App bleibt offen“ akzeptabel, oder reicht iOS als Gast
   im Browser?
3. Store oder nur Hobby-Verteilung (Android-APK, bis 50 Geräte; iOS ohne
   Store nur über TestFlight bzw. eigene Geräte)?
4. Kartenauswahl einer Store-App: nur Cloud Edition und eigene Karten, oder
   CVH-Sets trotz Anti-DRM-Frage?

## Quellen

- Apple TN3179 Local Network Privacy: https://developer.apple.com/documentation/technotes/tn3179-understanding-local-network-privacy
- Apple Forum zu Servern im Hintergrund: https://developer.apple.com/forums/thread/750136
- Apple App Review Guidelines: https://developer.apple.com/app-store/review/guidelines/
- Apple Altersfreigaben 2025/2026: https://developer.apple.com/news/upcoming-requirements/?id=07242025a
- Apple DSA-Trader: https://developer.apple.com/help/app-store-connect/manage-compliance-information/manage-european-union-digital-services-act-trader-requirements/
- Android Foreground-Service-Typen: https://developer.android.com/develop/background-work/services/fg-service-types
- Android Developer-Verifizierung: https://developer.android.com/developer-verification/guides/faq
- Google Play UGC-Policy: https://support.google.com/googleplay/android-developer/answer/9876937
- Google Play Trader-Status: https://support.google.com/googleplay/android-developer/answer/17594752
- Google Play Testpflicht neuer Konten: https://support.google.com/googleplay/android-developer/answer/14151465
- Capacitor 8: https://ionic.io/blog/announcing-capacitor-8
- uSockets: https://github.com/uNetworking/uSockets
- Chrome Local Network Access: https://developer.chrome.com/blog/local-network-access
- CC BY-NC-SA 2.0: https://creativecommons.org/licenses/by-nc-sa/2.0/legalcode
- GPL und App Store (VLC): https://michelf.ca/blog/2011/gpl-ios-app-store
