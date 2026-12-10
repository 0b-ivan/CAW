# Spielregeln und Modi

Kurzfassung für Mitspieler und Entwickler. Maßgeblich bleibt
[KONZEPT.md Abschnitt 4](KONZEPT.md#4-spielregeln-übernommen-aus-der-firmware);
die Regeln stammen aus der X4-Firmware und werden nicht neu erfunden.

## Ablauf einer Runde

1. Eine schwarze Karte (Frage) liegt offen. Ein Spieler ist **Juror**.
2. Alle anderen legen so viele weiße Karten, wie die Frage Lücken hat
   (`___`): Pick 1, 2 oder 3. Bei Pick 3 ziehen alle vorher zwei Karten extra.
3. Der Juror sieht alle Sätze anonym und kürt den besten. Der Gewinner bekommt
   einen Punkt (mit Joker zwei, siehe unten).
4. Alle füllen auf die Handgröße auf, der Juror rotiert.

## Einstellungen des Hosts

Unter `≡` → SPIELREGELN, Details in [UI-KONZEPT.md 4.10](UI-KONZEPT.md#410-host-bereich-menü---host):

| Einstellung | Werte | Wann änderbar |
|---|---|---|
| Runden | 3/5/8/10/12/15/20/30, auf ein Vielfaches der Spielerzahl gerundet | nur in der Lobby |
| Handkarten | 3–10, Standard 7 | nur in der Lobby |
| Antwort-Uhr, Juror-Uhr, Auto-Weiter | aus oder Sekunden | jederzeit |
| Rando Cardrissian | an/aus: ein Phantom-Spieler legt zufällige Karten | jederzeit |
| Packs und Kategorien | bis zu 16 Packs, Erwachsenen-Kategorien standardmäßig aus | nur in der Lobby |

## Grenzen

- 3–12 Spieler (bis Dez. 2026: 8, [#65](https://github.com/0b-ivan/CAW/issues/65)).
  Der Host muss nicht mitspielen.
- Ein Deck braucht beim Start mindestens `Spieler × Hand + (Spieler − 1) ×
  größter Draw + 3` weiße Karten: 24 bei 3 Spielern und Hand 7 ohne Draw 2,
  109 bei 12 Spielern mit Draw 2. Reicht es nicht, sagt der Host-Bildschirm
  „ZU WENIG ANTWORTKARTEN FÜR SO VIELE SPIELER“. Ein eigenes Deck (höchstens
  100 Antworten) reicht allein bei Hand 7 für bis zu 11 Spieler mit Draw 2
  oder 13 ohne.
- Pause, 15 Sekunden Warten auf fehlende Spieler, Kick, „nochmal“-Abstimmung:
  [KONZEPT.md Abschnitt 4](KONZEPT.md#4-spielregeln-übernommen-aus-der-firmware).

## Mischen und Wiederholungen

- Jeder Raum mischt mit einem eigenen Zufalls-Seed (`/dev/urandom`). Innerhalb
  eines Raums kommt keine Frage und keine weiße Karte doppelt, bis der Stapel
  einmal durch ist; „nochmal“ und ein Server-Neustart behalten den Stapel.
- Seit 1.11.0 merkt sich der **Browser des Hosts** die Fragen und gespielten
  Antworten seiner letzten Räume (bis 600 Karten, nur Hashes der Kartentexte in
  `localStorage`, `caw.recent`). Beim START schickt er sie mit; der Server legt
  sie zurück, als wären sie schon gezogen. Höchstens die Hälfte jedes Stapels
  wird zurückgelegt, die neuesten zuerst, damit genug frische Karten bleiben.
- Warum: Der Zufall war nie das Problem (Messung 10.12.2026: Überlappung
  zwischen Räumen genau wie bei echtem Zufall), sondern die Deckgröße. Mit der
  Cloud Edition (100 Fragen) kannte eine feste Runde ohne das in der 5. Session
  schon ein Drittel der Fragen.
- Code: `session/RecentCards.cpp`, `web/play/recent.js`, `holdBackPrompt`/
  `holdBackAnswer` in `CardPartyCore.h` (CAW-Erweiterung, nicht aus der Firmware).

## Joker

CAW-Erweiterung, nicht aus der Firmware (seit 1.5.0).

- Besonders gute weiße Karten sind **Joker** und tragen einen Goldrahmen.
  Welche das sind, legt das Pack in [`jokers.txt`](cardpacks/README.md#jokerstxt) fest.
- Gewinnt ein Satz mit mindestens einem Joker, gibt es **einen Bonuspunkt**
  (2 statt 1), auch bei Pick 2/3 höchstens einen.
- Ein Joker, der nicht gewinnt, zählt nichts. Darum sieht der Juror beim
  Bewerten keine Markierung; sichtbar ist sie nur auf der eigenen Hand und bei
  der Auflösung.
- Code: `CardPartyCore.h` (`bonus()`), `packs/JokerList.cpp`.

## AWS-Modus

Ein Schalter unter `≡` → KARTEN-PACKS, sichtbar nur, wenn ein Pack mit
`"awsMode": true` geladen ist (heute die Cloud Edition).

- Die Runde spielt nur mit den AWS-Packs; die Kopfzeile zeigt `C/A/WS` mit Smile.
- Details, Aussehen und Markenfrage: [cardpacks/AWS-MODUS.md](cardpacks/AWS-MODUS.md).

### Untermischen

Im AWS-Modus kann der Host schwarze Karten aus anderen Packs dazunehmen
(`mix-<pack-id>`):

- nur Fragen mit einer Lücke am Satzende, direkt nach einem Doppelpunkt oder
  ohne Lücke (`CsvPack::mixable`),
- höchstens 25 % aller Fragen, gleichmäßig über die gemischten Packs verteilt,
- nie fremde weiße Karten, nie eigene Karten eines Raums.

Warum so: Mischtest in [cardpacks/AWS-MODUS.md](cardpacks/AWS-MODUS.md#mischtest-10122026).

## Eigene Karten und Vorschläge

- **Host-Editor** (`≡` → HOST → EIGENE KARTEN): bis zu 100 Fragen und 100
  Antworten pro Raum, nur in der Lobby, mit JSON-Import/-Export. Siegersätze
  mit eigenen Karten gehen nicht in die Ruhmeshalle.
- **Ruhmeshalle** nur mit Häkchen beim Beitreten; `≡` → RUHMESHALLE → MICH
  AUSTRAGEN löscht alles zum Gerät.
- **KARTE VORSCHLAGEN:** Spieler reichen in der Lobby Karten ein, der Host nimmt
  sie an oder lehnt ab.
- Regeln und Schnittstellen: [KONZEPT-CPP-BACKEND.md Abschnitt 14 und 14a](KONZEPT-CPP-BACKEND.md#14-eigene-karten-im-browser-nach-m8),
  Ansichten: [UI-KONZEPT.md 5a/5b](UI-KONZEPT.md#5a-eigene-karten--host-editor-nach-m8).

## Big Screen

Optional. Zeigt nur öffentliche Daten: Frage, Uhr, eingesetzte Sätze in der
Juror-Phase (ab 5 Antworten zweispaltig), Sieger, Endstand. Nie eine Hand.
Ansichten: [UI-KONZEPT.md Abschnitt 5](UI-KONZEPT.md#5-big-screen-scodescreen).
