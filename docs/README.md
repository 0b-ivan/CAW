# Dokumentation

Einstieg in die CAW-Doku. Jedes Thema hat genau ein Zuhause; diese Seite
sagt nur, wo es steht. Das [README](../README.md) im Repo-Wurzelverzeichnis
bleibt die Kurzvorstellung mit Schnellstart.

## Ich will …

| … | Lies |
|---|---|
| verstehen, wie CAW aufgebaut ist | [ARCHITEKTUR.md](ARCHITEKTUR.md) |
| wissen, wie gespielt wird und was die Modi tun | [SPIELREGELN.md](SPIELREGELN.md) |
| ein Kartenpack anlegen oder ändern | [cardpacks/README.md](cardpacks/README.md) |
| wissen, woher die Karten kommen und unter welcher Lizenz | [cardpacks/](cardpacks/) (eine Datei je Quelle) |
| verstehen, wie Feedback von der Website zu Issues wird | [operations/CHANGELOG.md](operations/CHANGELOG.md) | Changelog-Fragmente, Versionen als Git-Tags, Anzeige im Footer |
| [operations/FEEDBACK.md](operations/FEEDBACK.md) |
| deployen, Backups prüfen, im Betrieb etwas nachsehen | [operations/BETRIEB.md](operations/BETRIEB.md) |
| den Hetzner-Server und den Tunnel von Grund auf einrichten | [operations/HETZNER-CLOUDFLARE.md](operations/HETZNER-CLOUDFLARE.md) |
| lokal bauen und testen | [README: Entwicklung und Tests](../README.md#entwicklung-und-tests) |
| eine Oberfläche gestalten | [UI-KONZEPT.md](UI-KONZEPT.md) |
| wissen, was als Nächstes kommt | [ROADMAP.md](ROADMAP.md), [TODO.md](TODO.md), [Issues](https://github.com/0b-ivan/CAW/issues) |
| sehen, was sich für Spieler geändert hat | live unter [caw.obivan.org/changelog.html](https://caw.obivan.org/changelog.html) |
| einen Changelog-Eintrag schreiben, Versionen verstehen | [operations/CHANGELOG.md](operations/CHANGELOG.md) |

## Alle Dokumente

### Konzepte (verbindliche Entscheidungen)

| Dokument | Inhalt |
|---|---|
| [KONZEPT.md](KONZEPT.md) | Ziel, Rollen, Ablauf, Spielregeln, Performance-Budgets, Datenmodell. Technik-Abschnitte sind teils veraltet (Node.js), dort gilt das C++-Konzept. |
| [KONZEPT-CPP-BACKEND.md](KONZEPT-CPP-BACKEND.md) | Backend in C++, Prozessablauf, Protokoll, Deploy mit eingefrorenem Spielstand. **Hat Vorrang** bei Technikfragen. |
| [UI-KONZEPT.md](UI-KONZEPT.md) | Gestaltung, Design-Tokens, jede Ansicht auf Handy und Big Screen |
| [KONZEPT-APP.md](KONZEPT-APP.md) | Entwurf: CAW-Server als Prozess auf Android/iOS, Browser als Clients, Spike zuerst (nicht entschieden) |

### Überblick (diese Struktur)

| Dokument | Inhalt |
|---|---|
| [ARCHITEKTUR.md](ARCHITEKTUR.md) | Komponenten, Code-Landkarte, Datenhaltung, Netzweg |
| [SPIELREGELN.md](SPIELREGELN.md) | Regeln in Kurzform, Joker, AWS-Modus, Untermischen, eigene Karten |

### Kartenpacks

| Dokument | Inhalt |
|---|---|
| [cardpacks/README.md](cardpacks/README.md) | Packformat: `packs.json`, CSV `typ,text`, `jokers.txt`, deutsche Lückenregeln, Prüfskript |
| [cardpacks/CARDS-VS-HUMANITY.md](cardpacks/CARDS-VS-HUMANITY.md) | Die sechs deutschen CVH-Sets, Quellen, Lizenz |
| [cardpacks/PRIOR99.md](cardpacks/PRIOR99.md) | Prior99-Import (opt-in, Rechte offen) |
| [cardpacks/CLOUD-EDITION.md](cardpacks/CLOUD-EDITION.md) | Cloud Edition: Herkunft, Inhalt, Qualitätsprüfung, Joker |
| [cardpacks/AWS-MODUS.md](cardpacks/AWS-MODUS.md) | AWS-Modus, Untermischen schwarzer Karten, Aussehen |

### Betrieb

| Dokument | Inhalt |
|---|---|
| [operations/BETRIEB.md](operations/BETRIEB.md) | Pipeline, Workflows, Skripte in `bin/`, Konfiguration, typische Handgriffe |
| [operations/FEEDBACK.md](operations/FEEDBACK.md) | Feedback-Seite, Limits, Weg zu GitHub-Issues, Moderation |
| [operations/HETZNER-CLOUDFLARE.md](operations/HETZNER-CLOUDFLARE.md) | Einrichtung Hetzner + Cloudflare Tunnel, Automatik, Rollback, Backups |

### Planung, Nachweise, Sonstiges

| Dokument | Inhalt |
|---|---|
| [ROADMAP.md](ROADMAP.md) · [TODO.md](TODO.md) | Meilensteine M0–M10 und Häkchenliste |
| [validation/](validation/) | Prüfberichte und Abnahmen (z. B. [Produktion 02.11.2026](validation/PRODUCTION-2026-11-02.md)) |
| [releases/](releases/) | Release-Notizen |
| [GPT-PROMPT.md](GPT-PROMPT.md) | Historischer Start-Prompt für M0/M1 (nur noch als Nachweis) |
| [../CLAUDE.md](../CLAUDE.md) | Arbeitsregeln für Agenten (gelten auch für Menschen) |

## Tickets

Offene Arbeit steht als [GitHub-Issue](https://github.com/0b-ivan/CAW/issues)
und auf dem Projekt-Board. Labels:

| Label | Bedeutung |
|---|---|
| `bug` · `enhancement` · `documentation` | Art der Arbeit |
| `feedback` · `card` | Kam anonym über die Website bzw. ist eine gemeldete Karte ([FEEDBACK.md](operations/FEEDBACK.md)) |
| `bereich: server` · `web` · `karten` · `betrieb` · `recht` | Betroffener Teil |
| `prio: hoch` · `mittel` · `niedrig` | Reihenfolge |
| `wartet: extern` | Blockiert durch Dritte (Zustimmung, Dashboard, anderer Strang) |

## Regeln für diese Doku

- Doku für Menschen auf Deutsch, Code und Kommentare auf Englisch.
- Ein Thema, ein Dokument. Steht etwas schon woanders, wird verlinkt statt kopiert.
- Ändert sich eine Entscheidung, zuerst das Konzept anpassen, dann den Code.
- Jeder PR, den Spieler bemerken, bringt ein Changelog-Fragment
  `changelog.d/<thema>.json` mit, ohne Versionsnummer; die Version vergibt der
  Deploy als Git-Tag. Alles andere bekommt das Label `changelog: keiner`.
  Siehe [operations/CHANGELOG.md](operations/CHANGELOG.md).
