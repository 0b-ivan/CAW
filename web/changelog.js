// What changed for players, newest first. The newest version is the one in the footer.
// New entries are not written here: every PR adds a fragment changelog.d/<topic>.json,
// the deploy gives it a version (git tag changelog-X.Y.Z) and writes
// changelog-releases.json next to this file (docs/operations/CHANGELOG.md).
// This list is the history from before fragments; it stays as it is.
const history = [
  {
    version: '1.14.0',
    date: '2026-12-10',
    de: [
      'FEEDBACK und KARTE MELDEN im Spiel aufgeräumt: klare Abschnitte, Zeichenzähler; was mitgeschickt wird, steht hinter einem „?“.',
      'Der Hinweis sagt jetzt richtig, dass Meldungen erst nach Freigabe öffentlich werden.',
      'ZURÜCK im Menü hat den Pfeil links, wo es hingeht.',
      'Auf der FEEDBACK-Seite steht der Hinweis hinter einem „?“, OFFEN und ERLEDIGT lassen sich aufklappen.',
    ],
    en: [
      'FEEDBACK and REPORT A CARD in the game tidied up: clear sections, a character count; what is sent along sits behind a “?”.',
      'The note now correctly says that reports only go public after they are released.',
      'BACK in the menu has its arrow on the left, where it goes.',
      'On the FEEDBACK page the note sits behind a “?”, and the OPEN and DONE lists fold open.',
    ],
  },
  {
    version: '1.13.0',
    date: '2026-12-10',
    de: [
      'Neues Pack DOWNTIME: IT-Nerd-Humor nach „Cards Against Downtime“, nur für Erwachsene, nicht vorausgewählt, mit Jokern und im AWS-MODUS.',
    ],
    en: [
      'New pack DOWNTIME: IT nerd humour after “Cards Against Downtime”, adults only, not selected by default, with jokers and in AWS MODE.',
    ],
  },
  {
    version: '1.11.0',
    date: '2026-12-10',
    de: [
      'Weniger Wiederholungen: Der Browser des Hosts merkt sich die Karten seiner letzten Runden, der nächste Raum startet mit anderen Fragen und Antworten.',
    ],
    en: [
      'Fewer repeats: the host\'s browser remembers the cards of its last games, so the next room starts with other prompts and answers.',
    ],
  },
  {
    version: '1.10.0',
    date: '2026-12-10',
    de: [
      'RUHMESHALLE nur noch auf Wunsch: Häkchen beim Beitreten, sonst bleibt dein Name draußen.',
      'MICH AUSTRAGEN in der Ruhmeshalle löscht alles zu deinem Gerät, auch mitten in der Partie.',
      'Einträge von vor dieser Version sind versteckt, bis ihr Gerät mit Häkchen wieder mitspielt.',
    ],
    en: [
      'WALL OF FAME only if you want it: tick the box when joining, otherwise your name stays out.',
      'REMOVE ME on the Wall of Fame deletes everything about your device, even mid-match.',
      'Entries from before this version are hidden until their device plays again with the box ticked.',
    ],
  },
  {
    version: '1.9.0',
    date: '2026-12-10',
    de: [
      'FEEDBACK und KARTE MELDEN erscheinen erst öffentlich, wenn der Betreiber sie gelesen und freigegeben hat.',
      'Das Issue nennt den Browser nur noch grob („Chrome 158 / macOS“), und der Spielkontext verrät deine Rolle nicht mehr.',
      'Skriptfehler gehen nur noch mit ihrer Art mit, ohne die Daten, die der Browser darin zitiert.',
      'Eigene Karten einer Runde lassen sich nicht mehr öffentlich melden.',
    ],
    en: [
      'FEEDBACK and REPORT A CARD only go public once the operator has read and released them.',
      'The issue names the browser only roughly (“Chrome 158 / macOS”), and the game context no longer reveals your role.',
      'Script errors are sent only as their kind, without the data the browser quotes in them.',
      'A room\'s own cards can no longer be reported publicly.',
    ],
  },
  {
    version: '1.8.0',
    date: '2026-12-10',
    de: [
      'DATENSCHUTZ neu geschrieben: was wo liegt, wie lange, auf welcher Rechtsgrundlage, wer es bekommt und welche Rechte du hast.',
      'DATENSCHUTZ und IMPRESSUM sind jetzt auch beim Beitreten und im ≡-Menü verlinkt.',
      'KARTE MELDEN sagt vor dem Senden, dass die Meldung öffentlich erscheint.',
      'IP-Adressen für den Missbrauchsschutz vergisst der Server spätestens nach gut einer Stunde.',
    ],
    en: [
      'PRIVACY rewritten: what is kept where, for how long, on which legal basis, who receives it and what your rights are.',
      'PRIVACY and IMPRINT are now also linked when joining and in the ≡ menu.',
      'REPORT A CARD says before sending that the report appears publicly.',
      'The server forgets IP addresses kept for abuse protection after a little over an hour at most.',
    ],
  },
  {
    version: '1.7.2',
    date: '2026-12-10',
    de: [
      'Behoben: Nach einem Update blieb die Spielseite bei VERBINDE MIT DER SESSION hängen.',
    ],
    en: [
      'Fixed: after an update the game page could hang at CONNECTING TO THE SESSION.',
    ],
  },
  {
    version: '1.7.1',
    date: '2026-12-10',
    de: [
      'Neue Doku im Repo: Spielregeln und Modi, Kartenformat für eigene Packs, Feedback-Weg und Betrieb an einem Einstieg (docs/README.md).',
    ],
    en: [
      'New docs in the repository: rules and modes, card format for your own packs, the feedback path and operations, all from one entry point (docs/README.md).',
    ],
  },
  {
    version: '1.7.0',
    date: '2026-12-10',
    de: [
      'FEEDBACK schlägt beim Tippen schon Gemeldetes vor: [ +1 ] statt einer neuen Meldung.',
      'Jede Meldung bekommt einen Status-Link; DEINE MELDUNGEN zeigt, was daraus wurde.',
    ],
    en: [
      'FEEDBACK suggests what was already reported while you type: [ +1 ] instead of a new report.',
      'Every report gets a status link; YOUR REPORTS shows what became of it.',
    ],
  },
  {
    version: '1.6.0',
    date: '2026-12-10',
    de: [
      'Feedback direkt im Spiel über ≡ → FEEDBACK, ohne die Partie zu verlassen.',
      'KARTE MELDEN: eine Karte als Tippfehler, Grammatik oder zu krass melden.',
      'Fehlerberichte bringen Spielphase, Packs, Bildschirm und letzte Fehler mit, sichtbar vor dem Senden.',
      'AWS-MODUS mit eigenem Look: C/A/WS-Marke, Smile auf Karten und Joker, Juror-Krone, Siegerbanner.',
    ],
    en: [
      'Feedback right in the game via ≡ → FEEDBACK, without leaving the match.',
      'REPORT A CARD: flag a card for a typo, grammar or as too harsh.',
      'Bug reports carry game phase, packs, screen and recent errors, shown before sending.',
      'AWS MODE gets its own look: C/A/WS brand, smile on cards and jokers, juror crown, win banner.',
    ],
  },
  {
    version: '1.5.0',
    date: '2026-12-10',
    de: [
      'Neues Pack CLOUD EDITION für Cloud- und Ops-Leute, nur für Erwachsene und nicht vorausgewählt.',
      'Mit der Cloud Edition erscheinen der AWS-MODUS im Pack-Menü und Joker-Karten mit Goldrahmen.',
    ],
    en: [
      'New pack CLOUD EDITION for cloud and ops people, adults only and not selected by default.',
      'With the Cloud Edition, AWS MODE appears in the pack menu, and joker cards with a gold frame.',
    ],
  },
  {
    version: '1.4.0',
    date: '2026-12-10',
    de: [
      'FEEDBACK zeigt, was gemeldet wurde: offen, erledigt oder abgelehnt.',
      'Höchstens 3 Feedback-Nachrichten pro Stunde und Anschluss.',
    ],
    en: [
      'FEEDBACK shows what has been reported: open, done or declined.',
      'At most 3 feedback messages per hour and connection.',
    ],
  },
  {
    version: '1.3.0',
    date: '2026-12-10',
    de: [
      'FEEDBACK direkt auf der Seite: Fehler oder Idee abschicken, ohne GitHub-Konto. Es erscheint als öffentliches Issue.',
      'KARTE VORSCHLAGEN: Spieler reichen in der Lobby eigene Karten ein, der Host nimmt sie an oder lehnt ab.',
      'Lizenzseite als Tabelle: eine Zeile pro Kartenquelle, mit Links zu Quelle und Lizenztext.',
      'FEEDBACK sagt nur noch „Danke“, wenn die Nachricht wirklich gespeichert wird.',
    ],
    en: [
      'FEEDBACK right on the site: send a bug or an idea without a GitHub account. It appears as a public issue.',
      'SUGGEST A CARD: players submit their own cards in the lobby, the host accepts or rejects them.',
      'License page as a table: one row per card source, with links to the source and the license text.',
      'FEEDBACK only says thanks when the message is really stored.',
    ],
  },
  {
    version: '1.2.0',
    date: '2026-12-10',
    de: [
      'Versionsnummer in der Fußzeile, mit dieser Liste der Änderungen.',
      'FEEDBACK: Fehler melden oder Ideen vorschlagen, direkt als GitHub-Issue.',
      'Updates frieren laufende Spiele kurz ein und setzen sie danach fort, statt sie abzubrechen.',
    ],
    en: [
      'Version number in the footer, with this list of changes.',
      'FEEDBACK: report bugs or suggest ideas, straight into a GitHub issue.',
      'Updates briefly freeze running games and resume them instead of ending them.',
    ],
  },
  {
    version: '1.1.0',
    date: '2026-11-03',
    de: [
      'Standardmäßig 7 Handkarten; der Host legt vor dem Start 3–10 fest.',
      'Die ganze Hand scrollt, statt zu blättern.',
      'Eine goldene Krone zeigt den Host in Lobby und Kopfzeile.',
      'Eigene Karten pro Raum über den Karten-Editor des Hosts.',
      'Optionales deutsches Erwachsenen-Deck (Prior99), nur auf Wunsch des Hosts.',
      'Eingesetzte Antworten erscheinen als geprägtes Plastikband.',
      'Anleitung auf der Startseite und ein kürzeres Intro.',
      'QR-Code und Einladungslink nur, wenn die Adresse wirklich erreichbar ist.',
      'Spielstände überstehen Neustarts und kurze Ausfälle besser; tägliche Backups.',
    ],
    en: [
      '7 cards in hand by default; the host can set 3–10 before the start.',
      'The whole hand scrolls instead of paging.',
      'A gold crown marks the host in the lobby and the header.',
      'Custom cards per room with the host\'s card editor.',
      'Optional German adult deck (Prior99), only if the host picks it.',
      'Inserted answers look like embossed plastic label tape.',
      'A guide on the start page and a shorter intro.',
      'QR code and invite link only when the address is really reachable.',
      'Games survive restarts and short outages better; daily backups.',
    ],
  },
  {
    version: '1.0.0',
    date: '2026-10-31',
    de: [
      'Erste Version: 3–8 Handys im Browser, optional ein Big Screen für TV oder Beamer.',
      'Spielregeln aus der CrossPlay-X4-Firmware: Pick 1–3, Abwerfen, Rando, Uhren, Pause, Rematch.',
      'Sechs deutsche Cards-vs-Humanity-Sets.',
      'Name·Wort pro Gerät, Siegersätze und Ruhmeshalle.',
    ],
    en: [
      'First version: 3–8 phones in the browser, optionally a big screen for a TV or projector.',
      'Game rules from the CrossPlay X4 firmware: pick 1–3, discard, Rando, clocks, pause, rematch.',
      'Six German Cards vs Humanity sets.',
      'Name·word per device, winning sentences and the Wall of Fame.',
    ],
  },
];

// Shown where the releases file is missing (local, CI) or slow.
export const historyVersion = history[0].version;
// Old names for pages still cached from before fragments (Cloudflare keeps JS up to 4 h).
export const changelog = history;
export const currentVersion = historyVersion;

// Releases from fragments above the history. Optional: after two seconds the pages
// show the history alone rather than wait.
export async function loadChangelog() {
  try {
    const response = await fetch('/changelog-releases.json', { cache: 'no-store', signal: AbortSignal.timeout(2000) });
    if (response.ok) return [...await response.json(), ...history];
  } catch {
    // Fall through to the history.
  }
  return history;
}

export async function loadCurrentVersion() {
  return (await loadChangelog())[0].version;
}

// The deployed image tag from the server: a release tag stays, a commit is shortened.
// Optional: after two seconds the pages render without it rather than wait.
export async function fetchBuild() {
  try {
    const response = await fetch('/api/version', { cache: 'no-store', signal: AbortSignal.timeout(2000) });
    if (!response.ok) return null;
    const { build } = await response.json();
    return build.startsWith('sha-') ? build.slice(4, 11) : build;
  } catch {
    return null;
  }
}
