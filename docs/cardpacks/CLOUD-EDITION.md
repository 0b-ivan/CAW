# Cloud Edition

Deutsches Pack für Cloud- und Ops-Leute: 100 schwarze, 528 weiße Karten, dazu
42 Joker. Liegt unter `assets/cardpacks/cloud-edition/`, ist nicht
vorausgewählt und bildet mit `"awsMode": true` das Deck des AWS-Modus
(siehe [AWS-MODUS.md](AWS-MODUS.md)).

## Herkunft und Lizenz

- Vorlage: „Cards Against the Cloud“ von Geisersoft
  (<https://github.com/michaelgeiser/cards-against-the-cloud/>), CC BY 4.0.
- CAW hat die Karten nicht wörtlich übersetzt, sondern frei auf Deutsch neu
  geschrieben (Ops-Denglisch, deutsche Firmenrealität). Das ist eine
  Bearbeitung im Sinne der Lizenz; die Änderungen stehen in
  `assets/cardpacks/cloud-edition/ATTRIBUTION.md`.
- Weiße Karten 451–528 sind eigene Karten von CAW (aktuelles AWS, Claude, GPT,
  Vibecoding), ebenfalls unter CC BY 4.0.
- Den Namen oder das Logo von Geisersoft nicht als Branding verwenden.
- Das Downtime-Pack (Paessler) folgt denselben Konventionen, hat aber keine
  Lizenz; siehe [DOWNTIME.md](DOWNTIME.md).

## Inhalt

Nur für Erwachsene: Sex, Tod, Körper und Peinlichkeit treffen auf IT. Tabu sind
Sexuelles mit Azubis, Praktikanten oder möglichen Minderjährigen, Spott über
geschützte Gruppen, Sexuelles über reale Personen und Tiere in sexuellem
Zusammenhang.

## Grammatik-Konventionen

Gelten für jedes deutsche Pack:

- Eine Lücke (`___`) steht nur an einer Nominativ-Stelle ohne Kongruenz: keine
  Präposition oder Artikel davor, kein Verb oder Relativpronomen danach.
- Direkt hinter jeder Lücke folgt `.`, `:`, `?` oder `!`, weil weiße Karten
  mit Relativsatz sonst den Folgetext verschlucken. Aufzählungen als getrennte
  Sätze.
- Weiße Karten sind Nominalphrasen im Nominativ, großgeschrieben, ohne
  Satzzeichen am Ende, zwei bis sechs Wörter. Das Deck duzt.

`bin/check-card-grammar.py <csv>` prüft die Regeln für einzelne Karten und alle
Paare aus Lücke und weißer Karte (63.888 Paare, 0 Verstöße). Das Skript ist
keine echte Grammatikprüfung; Stichproben von Hand bleiben nötig. Die CI
führt es über `tests/test_cloud_edition_pack.py` aus.

## Qualitätsprüfung (10.12.2026)

Zufällige Paare, von Hand gelesen: Grammatik 99,2 % korrekt, kein Paar falsch.
Humor: „zündet“ 26 %, „unlustig“ 13 % (vorher 43 %). Die letzten rund 40
ersetzten Karten sind nur vom Skript geprüft.

## Joker

`jokers.txt` listet 42 weiße Karten (Goldrahmen, ein Bonuspunkt). Jede Zeile
muss exakt einer Antwort aus `cloud.csv` entsprechen, sonst lädt der Server
das Pack nicht. Wer eine Karte umformuliert, passt die Joker-Liste mit an.
