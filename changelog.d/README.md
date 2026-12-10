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

`type` ist `feat` (neue Version x.Y.0) oder `fix` (x.y.Z). Nach dem Merge macht
der Release-Workflow daraus einen Eintrag in `web/changelog.js` und löscht die
Datei. Alles Weitere: [docs/operations/CHANGELOG.md](../docs/operations/CHANGELOG.md).
