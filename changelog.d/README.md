# Changelog-Fragmente

Jeder PR, den Spieler bemerken, legt hier eine Datei `<thema>.json` an, ohne
Versionsnummer:

```json
{
  "type": "feat",
  "de": ["Neues Pack DOWNTIME: IT-Nerd-Humor, nur für Erwachsene."],
  "en": ["New pack DOWNTIME: IT nerd humour, adults only."]
}
```

`type` ist `feat` (neue Version x.Y.0) oder `fix` (x.y.Z). Die Version vergibt
der Deploy als Git-Tag `changelog-X.Y.Z`; die Datei bleibt liegen. Alles
Weitere: [docs/operations/CHANGELOG.md](../docs/operations/CHANGELOG.md).
