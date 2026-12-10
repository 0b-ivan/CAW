# AWS-Modus

Der Host schaltet ihn unter ≡ → KARTEN-PACKS ein. Dann spielt die Runde nur mit
den Packs, deren `packs.json` `"awsMode": true` setzt (die Cloud Edition). Das
Downtime-Deck ist nicht lizenziert und bleibt draußen. Im Kopf jeder Seite und
auf dem Big Screen steht dann `C/A/WS` mit Smile (siehe unten).

## Schwarze Karten untermischen

Im AWS-Modus kann der Host schwarze Karten aus anderen Packs dazunehmen. Die Wahl
heißt intern `mix-<pack-id>` und läuft wie jede andere Pack-Wahl über den
`packs`-Befehl, in Snapshots und beim Wiederherstellen.

- Nur Fragen mit **einer** Antwort, deren Lücke fehlt (reine Frage), am Satzende
  steht oder direkt nach einem Doppelpunkt (`CsvPack::mixable`). Lücken mitten
  im Satz brauchen meist Kasus oder Verb, die eine fremde weiße Karte nicht hat.
- Höchstens 25 % aller Fragen im Deck (eigene / 3), gleichmäßig über die
  gemischten Packs verteilt, damit die Cloud-Fragen den Ton angeben.
- Fremde weiße Karten kommen nie mit. Eigene Karten eines Raums lassen sich
  nicht untermischen.
- Die Credits nennen die Quelle jedes untermischten Packs (CC BY-NC-SA verlangt das).

## Mischtest (10.12.2026)

Stichprobe von Hand gelesen, 60 Fremd-Fragen × 2 Cloud-Antworten (alle sieben
Fremd-Packs, ungefiltert), danach 40 Fragen mit dem Filter oben.

| | zündet | geht | flach/verwirrend | kaputt |
|---|---|---|---|---|
| ungefiltert (60 Fragen) | ~30 % | ~40 % | ~23 % | ~7 % |
| gefiltert (40 Fragen) | ~45 % | ~35 % | ~15 % | ~5 % |

Was trägt: offene Fragen mit Fallhöhe („Wie verlor ich meine Jungfräulichkeit?
Vendor Lock-in, unterschrieben für fünf Jahre“). Was stört: zwei Lücken, Lücken
nach Präposition („über Ein Code Review“), Popkultur-Setups ohne Anschluss an IT.
Kaputt waren vor allem Karten mit einem einzelnen `_` statt `___` in `fan-2.csv`;
seit 1.12.0 liest der Server sie als normale Lücke, der Filter oben gilt dann wie für alle anderen.

## Aussehen

Im Modus wird aus `C/A/W` `C/A/WS` mit Pfeil-Smile darunter. Derselbe Smile
sitzt auf der Fragekarte, in der Juror-Krone, dreht sich beim Verbinden und
steckt im GEWONNEN-Banner. Dateien in `web/assets/aws/`, Regeln in
UI-KONZEPT Abschnitt 12. Der Smile ist nach Ivans Vorlage nachgezeichnet und
spielt bewusst auf das Amazon-Logo an; Amazons Markenrichtlinien sehen solche
Anspielungen nicht gern. Auf Ivans Wunsch so umgesetzt (10.12.2026).
