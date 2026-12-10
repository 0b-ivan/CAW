# Downtime

Deutsches Pack mit IT-Nerd-Humor: 20 schwarze, 100 weiße Karten, 8 Joker.
Liegt unter `assets/cardpacks/downtime/`, ist nicht vorausgewählt und gehört
mit `"awsMode": true` zum Deck des AWS-Modus.

## Herkunft und Rechte

- Vorlage: „Cards Against Downtime“ der Paessler AG (2017, ein Werbegeschenk
  für PRTG-Nutzer). Seit 2024 heißt die Firma Paessler GmbH.
- **Keine Lizenz.** Ohne Lizenz gilt „alle Rechte vorbehalten“; die
  Bearbeitung öffentlich anzubieten ist ohne Zustimmung eine
  Urheberrechtsverletzung. Eine Abmahnung ist möglich.
- Ivan hat am 10.12.2026 entschieden, das Pack trotzdem aufzunehmen und die
  Zustimmung nachträglich einzuholen. Mail-Entwurf und Stand in Issue #68.
- Bei einer Absage wird das Pack sofort entfernt: Ordner, Abschnitt auf der
  Lizenzseite (`web/info/text.js`), Zählung im CI-Schritt, diese Datei.
- Die Lizenzseite nennt Paessler als Quelle mit dem Hinweis „keine Lizenz,
  Nutzung ohne ausdrückliche Zustimmung“.

## Bearbeitung

Gleicher Stil und gleiche Grammatik-Konventionen wie die
[Cloud Edition](CLOUD-EDITION.md): kurz, Ops-Denglisch, Fallhöhe, Nominativ-
Lücken mit Satzzeichen direkt dahinter. Karten über reale Personen,
Minderjährige, Praktikanten und lebende Tiere wurden ersetzt, drei weiße Karten
sind neu.

`bin/check-card-grammar.py` prüft alle 2.200 Paare (0 Verstöße), die CI führt
es über `tests/test_downtime_pack.py` aus. Eine Stichprobe von 30 Paaren ist
von Hand gelesen, ohne Grammatikfehler.
