# Changelog und Versionen

Was sich für Spieler ändert, steht live unter
[caw.obivan.org/changelog.html](https://caw.obivan.org/changelog.html); die
neueste Version steht im Footer. **Kein PR vergibt eine Versionsnummer.** PRs
bringen Fragmente mit, die Version entsteht beim Deploy als Git-Tag.

## Warum

Früher trug jeder PR seine eigene Version oben in `web/changelog.js` ein. Bei
parallelen PRs kollidierte nach jedem Merge jeder offene PR, und Versionen wurden
doppelt vergeben. Fragmente sind eigene Dateien pro PR, also gibt es keine
Konflikte, und die Nummer vergibt eine einzige Stelle in Merge-Reihenfolge. Es
gibt keinen Commit auf `main` außerhalb von PRs und keinen Bypass im Ruleset.

## Was ein PR tut

1. Eine Datei `changelog.d/<thema>.json` anlegen, Name frei, aber eindeutig
   (am einfachsten wie der Branch, z. B. `recent-cards-across-rooms.json`):

   ```json
   {
     "type": "fix",
     "de": ["Behoben: Nach einem Update blieb die Spielseite bei VERBINDE hängen."],
     "en": ["Fixed: after an update the game page could hang at CONNECTING."]
   }
   ```

   - `type`: `feat` (etwas Neues für Spieler) oder `fix` (Fehler behoben).
   - `de` und `en`: gleich viele Zeilen, je eine Zeile pro Punkt, Stil wie in
     den bisherigen Einträgen (aus Spielersicht, UI-Begriffe in GROSSBUCHSTABEN).
   - Keine Versionsnummer, kein Datum.
2. `web/changelog.js` nicht anfassen. Dort steht nur noch die Historie bis 1.13.0.
3. Prüfen: `bin/changelog check --base origin/main`.

PRs, die Spieler nicht bemerken (CI, Doku, Tests, Betrieb), bekommen statt eines
Fragments das Label **`changelog: keiner`**.

[`changelog-fragment.yml`](../../.github/workflows/changelog-fragment.yml) prüft
an jedem PR, dass ein gültiges Fragment dazukommt (oder das Label gesetzt ist)
und dass `web/changelog.js` unverändert bleibt. Der Check ist kein Pflicht-Check.

Die Fragmente bleiben nach dem Merge liegen und werden nie gelöscht. Einen
Tippfehler behebt ein späterer PR direkt in der Datei; die Version bleibt dabei
gleich.

## Wie die Version entsteht

Im Workflow **Deploy CAW to Hetzner** (`deploy-hetzner.yml`), nachdem die
`main`-CI für genau diesen Commit grün ist:

1. `bin/changelog tag` geht die First-Parent-Historie von `main` seit dem
   neuesten Tag `changelog-*` durch. Jeder Commit, der Fragmente **hinzufügt**
   (also jeder Squash-Merge eines PRs mit Fragment), bekommt einen Tag
   `changelog-X.Y.Z`: mit mindestens einem `feat` die nächste Minor-Version,
   sonst die nächste Patch-Version. Startpunkt ist die höchste Version der
   Historie in `web/changelog.js` (1.13.0).
2. Der Workflow pusht die neuen Tags mit `GITHUB_TOKEN`. Das Ruleset
   „main protect“ gilt nur für Branches, Tags sind davon nicht betroffen.
3. Auf dem Host holt `bin/deploy-hetzner` die Tags und schreibt mit
   `bin/changelog build` die Datei `web/changelog-releases.json` (nicht im
   Repo, in `.gitignore`). Ein Eintrag pro Tag, den der deployte Commit enthält,
   Datum = Tag des Merges in UTC, Features vor Fixes.
4. `web/changelog.js` lädt diese Datei und setzt sie über die Historie. Fehlt
   sie (lokal, CI) oder antwortet sie nicht binnen zwei Sekunden, zeigen Footer,
   Änderungsseite und Feedback-Kontext die Historie.

Ein Rollback (`bin/rollback-hetzner`) schreibt die Datei neu, sodass nur die
Versionen erscheinen, die der wiederhergestellte Commit enthält.

### Warum es kein Rennen gibt

- Getaggt wird nur in `deploy-hetzner.yml`, und dort nur ein Lauf gleichzeitig
  (`concurrency: caw-hetzner-production`), und nur, wenn der Commit noch der
  `HEAD` von `main` ist (`bin/verify-main-ci`).
- Ein abgelöster Lauf bricht vor dem Taggen ab. Der nächste Lauf taggt alle
  Commits seit dem letzten Tag nacheinander. Kommen zwei Merges schnell
  hintereinander, bekommt trotzdem jeder seine eigene Version, in
  Merge-Reihenfolge.
- Tags werden nie verschoben. Eine einmal vergebene Version bleibt, auch wenn
  ein Fragment später geändert wird.
- Ein ungültiges Fragment, das trotz roter PR-Prüfung gemergt wurde, wird mit
  Warnung übersprungen und blockiert keine späteren Deploys.

### Lokal ansehen

```sh
bin/changelog tag     # nur lokal, nicht pushen
bin/changelog build   # schreibt web/changelog-releases.json
```

Lokale Tags danach mit `git tag -d $(git tag -l 'changelog-*')` wieder löschen
und mit `git fetch --tags` die echten holen.

## Tags `v*`

`release.yml` baut bei einem Tag `v*` ein Release-Image mit Notizen aus
`docs/releases/`. Das ist unabhängig davon; die Changelog-Tags heißen bewusst
`changelog-*`, damit sie diesen Workflow nicht auslösen.
