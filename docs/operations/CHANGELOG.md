# Changelog und Versionen

Der Spieler-Changelog steht in [`web/changelog.js`](../../web/changelog.js)
(live unter [caw.obivan.org/changelog.html](https://caw.obivan.org/changelog.html)),
der oberste Eintrag ist die Version im Footer. **Niemand schreibt diese Datei von
Hand.** PRs liefern Fragmente, die Versionsnummer vergibt erst der Merge.

## Warum

Früher trug jeder PR seine eigene Version oben in `changelog.js` ein. Bei
parallelen PRs kollidierte nach jedem Merge jeder offene PR, und Versionen wurden
doppelt vergeben. Fragmente sind eigene Dateien pro PR, also gibt es keine
Konflikte, und die Nummer vergibt eine einzige Stelle nacheinander.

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
2. `web/changelog.js` nicht anfassen.
3. Prüfen: `bin/changelog check --base origin/main`.

PRs, die Spieler nicht bemerken (CI, Doku, Tests, Betrieb), bekommen statt eines
Fragments das Label **`changelog: keiner`**.

Der Workflow [`changelog-fragment.yml`](../../.github/workflows/changelog-fragment.yml)
prüft an jedem PR, dass ein gültiges Fragment dabei ist (oder das Label gesetzt
ist) und dass `web/changelog.js` unverändert bleibt.

## Was nach dem Merge passiert

[`changelog-release.yml`](../../.github/workflows/changelog-release.yml) läuft bei
jedem Push auf `main`, der Fragmente enthält:

1. Checkt den **neuesten** `main` aus, nicht den auslösenden Commit.
2. `bin/changelog release` fasst alle Fragmente zu **einem** neuen Eintrag
   zusammen: Version = höchste vorhandene Version + Minor, wenn ein `feat` dabei
   ist, sonst + Patch. Datum in UTC. Features zuerst, dann Fixes.
3. Prüft mit Node, dass `changelog.js` ladbar ist und die neue Version oben steht.
4. Löscht die Fragmente und pusht `chore(release): changelog X.Y.Z` direkt auf
   `main`.

Dieser Release-Commit startet CI und den Hetzner-Deploy wie jeder Merge. Ein
Merge-Commit, der noch Fragmente enthält, wird **nicht** deployt
(`deploy-hetzner.yml` überspringt ihn mit „WAITING FOR THE CHANGELOG RELEASE“),
weil der Release-Commit eine Minute später kommt und ihn ohnehin ablösen würde.

### Warum es kein Rennen gibt

- Nur dieser Workflow schreibt `web/changelog.js`.
- `concurrency: changelog-release` lässt immer nur einen Lauf gleichzeitig zu.
  Ein wartender Lauf ersetzt einen älteren wartenden, das ist harmlos: Jeder Lauf
  verarbeitet alle Fragmente, die auf dem neuesten `main` liegen.
- Landet zwischen Checkout und Push ein weiterer Merge, wird der Push abgelehnt
  (kein Fast-Forward). Der Lauf holt dann den neuen `main` und rechnet neu, bis
  zu fünf Versuche.
- Folge: Werden zwei PRs fast gleichzeitig gemergt, landen beide in **einer**
  Version. Das ist gewollt; eine Version ist ein Deploy, nicht ein PR.

### Wenn der Release fehlschlägt

Dann bleiben die Fragmente auf `main`, und jeder weitere Merge wartet auf den
Release, wird also nicht deployt. Ursache im Lauf von „Changelog release“
nachsehen (meist ein ungültiges Fragment, das trotz roter PR-Prüfung gemergt
wurde), per PR reparieren, der Release läuft beim nächsten Merge oder per
„Run workflow“ von Hand.

## Einrichtung (einmalig, Repo-Admin)

Der Ruleset „main protect“ verlangt für `main` einen PR. Ein Push mit
`GITHUB_TOKEN` könnte das nicht umgehen und würde außerdem weder CI noch Deploy
starten. Deshalb pusht der Workflow mit einem eigenen Deploy-Key:

1. Schlüssel erzeugen: `ssh-keygen -t ed25519 -N '' -C caw-changelog-release -f caw-changelog`
2. Settings → Deploy keys → Add deploy key: Inhalt von `caw-changelog.pub`,
   Titel `changelog-release`, **Allow write access** an.
3. Settings → Secrets and variables → Actions → New repository secret:
   Name `CHANGELOG_DEPLOY_KEY`, Inhalt von `caw-changelog` (privater Schlüssel).
   Danach beide Dateien lokal löschen.
4. Settings → Rules → Rulesets → „main protect“ → Bypass list → Add bypass →
   **Deploy keys** → Always allow.

Solange das Secret fehlt, schlägt der Release-Workflow mit einem Hinweis fehl,
und `deploy-hetzner.yml` deployt Commits mit Fragmenten wie bisher, nur ohne
neuen Changelog-Eintrag. Es geht also nichts verloren.

Sicherheit: Wer den Schlüssel hat, kann ohne PR auf `main` pushen. Er liegt nur
als Actions-Secret vor, das PRs aus Forks nicht bekommen, und wird nur von
`changelog-release.yml` benutzt, das ausschließlich Code von `main` ausführt.
