# Kartenpacks: Format

Wie ein Pack aussieht, damit der Server es lädt. Herkunft und Lizenz der
einzelnen Packs stehen in den Dateien daneben
([CVH](CARDS-VS-HUMANITY.md), [Prior99](PRIOR99.md),
[Cloud Edition](CLOUD-EDITION.md)). Rechtliche Regeln für fremde Karten:
[CLAUDE.md](../../CLAUDE.md) und [KONZEPT.md Abschnitt 8](../KONZEPT.md#8-kartenpacks-und-rechte).

## Ordner

```
assets/cardpacks/<quelle>/
  packs.json        Manifest, ein Eintrag je Pack
  <pack>.csv        Karten
  jokers.txt        optional: Joker-Liste
  ATTRIBUTION.md    Herkunft, Lizenz, Änderungen
  SHA256SUMS        optional: Prüfsummen unveränderter Quelldateien
```

Der Server lädt beim Start alle Ordner unter `PACKS_DIR` (im Image
`assets/cardpacks`). Ist ein Manifest ungültig, fällt der ganze Ordner weg;
ist eine CSV oder Joker-Liste kaputt, fällt nur dieses Pack weg. Beides steht
als Warnung im Log (`Pack manifest unreadable`, `Pack <id> skipped: …`). Ohne Packs spielt der Server mit
nummerierten Testkarten.

## packs.json

```json
{
  "_comment": "Herkunft in einem Satz; Details in ATTRIBUTION.md.",
  "packs": [
    {
      "id": "cloud-edition",
      "file": "cloud.csv",
      "title": "Cloud Edition",
      "language": "de",
      "license": "CC BY 4.0",
      "rightsHolder": "…",
      "sourceUrl": "https://…",
      "defaultSelected": false,
      "awsMode": true,
      "jokers": "jokers.txt"
    }
  ]
}
```

| Feld | Pflicht | Bedeutung |
|---|---|---|
| `id` | ja | eindeutig über alle Packs, landet in Snapshots; nie umbenennen |
| `file` | ja | CSV im selben Ordner, nur Dateiname, kein Pfad |
| `title` | ja | Anzeige im Pack-Menü |
| `language` | ja | `de` oder `en`; neue Sessions wählen Packs ihrer Sprache |
| `license`, `rightsHolder`, `sourceUrl` | ja | erscheinen in Lobby, Endstand und auf der Lizenzseite |
| `defaultSelected` | nein, Standard `true` | `false` für Erwachsenen- und Spezialpacks: Host muss sie bewusst wählen |
| `awsMode` | nein, Standard `false` | Pack gehört zum Deck des [AWS-Modus](AWS-MODUS.md) |
| `jokers` | nein | Dateiname der Joker-Liste |

Leere Pflichtfelder, falsche Typen oder `/` bzw. `..` in Dateinamen machen das
Manifest ungültig (`Messages::readPackManifest`).

## CSV

```csv
typ,text
b,"Pipeline rot. Schuld laut git blame: ___."
w,"Ein YAML-Arschgeweih"
```

- Erste Zeile `typ,text`. `b` = schwarze Karte (Frage), `w` = weiße Karte (Antwort).
- Höchstens 300 Bytes pro Karte (UTF-8).
- **Lücke = mindestens drei Unterstriche** (`___`). Die Zahl der Lücken ist der
  Pick (1–3); keine Lücke heißt Pick 1, die Antwort steht dann hinter der Frage.
  Pick 3 bedeutet automatisch Draw 2.
- Kurze Lücken (`_`, `__`) aus alten Quelldateien macht der Server beim Laden zu
  `___`, solange kein Buchstabe oder keine Ziffer folgt (`for_each` bleibt).
  Neue Packs schreiben trotzdem `___`.
- Für CSV-Packs ist das Pack selbst die Einheit, die der Host an- und abwählt.

## jokers.txt

```
# Kommentarzeilen mit #, leere Zeilen werden ignoriert.
Ein YAML-Arschgeweih
Eine Darmspiegelung per TeamViewer
```

- Eine weiße Karte pro Zeile, **Wort für Wort** wie in der CSV.
- Findet der Server eine Zeile nicht in der CSV, lädt er das Pack nicht. Wer
  eine Karte umformuliert, passt die Joker-Liste mit an.
- Spielregel dazu: [SPIELREGELN.md](../SPIELREGELN.md#joker).

## Deutsche Lückenregeln

Gelten für jedes neue deutsche Pack. Begründung und Beispiele:
[CLOUD-EDITION.md](CLOUD-EDITION.md#grammatik-konventionen).

- Lücke nur an einer Nominativ-Stelle ohne Kongruenz: keine Präposition oder
  kein Artikel davor, kein Verb oder Relativpronomen danach.
- Direkt hinter jeder Lücke steht `.`, `:`, `?` oder `!`.
- Schwarze Karten sind offene Fragen, auf die jedes „Ding“ passt; keine Karten,
  die Zitate, Namen oder Handlungen verlangen.
- Weiße Karten: Nominalphrase im Nominativ, großgeschrieben, ohne Satzzeichen
  am Ende, kurz. Das Deck duzt.

## Prüfen

```sh
python3 bin/check-card-grammar.py assets/cardpacks/<quelle>/<pack>.csv
python3 -m unittest discover -s tests -p 'test_*pack*.py'
ctest --test-dir build --output-on-failure
```

`check-card-grammar.py` prüft jede Karte und jedes Paar aus Lücke und weißer
Karte gegen die Regeln oben. Es ist keine echte Grammatikprüfung; eine
Stichprobe von Hand bleibt Pflicht. Für ein neues Pack einen Test nach dem
Muster von `tests/test_cloud_edition_pack.py` anlegen, damit die CI es prüft.

## Neues Pack, Checkliste

- [ ] Rechte geklärt und in `ATTRIBUTION.md` belegt (ohne Lizenz kein Import).
- [ ] Ordner, `packs.json`, CSV, optional `jokers.txt`.
- [ ] Prüfskript ohne Verstöße, Stichprobe gelesen.
- [ ] Lizenzseite: Die Tabelle kommt aus `/api/packs`; Zusatztexte in `web/info/text.js` (DE und EN). Dazu eine Doku-Datei hier im Ordner.
- [ ] Changelog-Eintrag in `web/changelog.js`.
