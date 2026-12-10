// Texts of the info pages (licenses, privacy, imprint, changelog, feedback) in German and English.
// The privacy text describes what this software stores; the operator checks it before going public.
export const texts = {
  de: {
    back: '[ ZUR STARTSEITE ]',
    licensesTitle: 'LIZENZEN',
    privacyTitle: 'DATENSCHUTZ',
    imprintTitle: 'IMPRESSUM',
    changelogTitle: 'ÄNDERUNGEN',
    buildLine: 'Läuft gerade: Version {0}, Build {1}.',
    feedbackTitle: 'FEEDBACK',
    feedbackIntro: 'Etwas kaputt oder eine Idee? Schreib es hier hinein. Du brauchst kein Konto.',
    feedbackKind: 'Art der Rückmeldung',
    reportBug: '[ FEHLER ]',
    suggestIdea: '[ IDEE ]',
    feedbackLabel: 'Was ist passiert, oder was wünschst du dir?',
    feedbackCounter: '{0} / {1} Zeichen',
    feedbackSend: '[ ABSCHICKEN ]',
    feedbackSending: 'Wird gesendet …',
    feedbackThanks: 'Danke, ist angekommen. Als Issue auf GitHub erscheint es meist innerhalb einer halben Stunde.',
    feedbackLength: 'Bitte {0} bis {1} Zeichen schreiben.',
    feedbackTooMany: 'Zu viele Nachrichten: pro Anschluss gehen 3 pro Stunde. Versuch es später noch einmal.',
    feedbackFailed: 'Konnte nicht gesendet werden. Versuch es später noch einmal.',
    feedbackNote: 'Mitgeschickt werden nur dein Text, die Version {0}, Browser-Kennung, ' +
      'Bildschirmgröße und Sprache. Alles erscheint öffentlich als Issue im GitHub-Repository ' +
      'von CAW, ohne Namen und ohne IP-Adresse. Keine Namen, Session-Codes oder Kontaktdaten ' +
      'eintragen. Im Spiel geht es auch über ≡ → FEEDBACK oder KARTE MELDEN.',
    reportedOpen: 'OFFEN ({0})',
    reportedClosed: 'ERLEDIGT ({0})',
    reportedNone: 'Nichts.',
    reportedBug: 'FEHLER',
    reportedIdea: 'IDEE',
    reportedCard: 'KARTE',
    reportedDeclined: 'abgelehnt',
    reportedCount: '+{0}',
    stateOpen: 'offen',
    stateDone: 'erledigt',
    similarHeading: 'SCHON GEMELDET? DANN LIEBER +1 STATT NEU:',
    voteSend: '[ +1 ]',
    voteCounted: '+1 gezählt',
    voteTooMany: 'zu viele, später',
    voteFailed: 'fehlgeschlagen',
    ticketSaved: 'Status-Link (auf diesem Gerät gemerkt):',
    ticketPending: 'eingegangen, Issue folgt',
    ownHeading: 'DEINE MELDUNGEN',
    packsHeading: 'KARTEN',
    packsColumns: ['SETS', 'QUELLE', 'LIZENZ'],
    packsNotes: [
      'Die Karten stehen unter eigener Lizenz, nicht unter der von CAW. Fast alle gehen auf Cards Against Humanity zurück.',
      'NC: keine kommerzielle Nutzung, auch nicht über Werbung oder Bezahlfunktionen. ' +
        'SA: Wer aus den Karten eigene Sets ableitet, muss sie ebenfalls unter CC BY-NC-SA 2.0 weitergeben.',
      'NSFW: Prior99 nennt GPL-3.0-or-later auf einer falschen Prämisse; das CAH-Original steht unter CC BY-NC-SA 2.0. ' +
        'Die Rechte an Übersetzungen und Fanbeiträgen sind weiterhin nicht abschließend geklärt.',
      'CLOUD EDITION: Bearbeitung von „Cards Against the Cloud“ von Geisersoft (CC BY 4.0), von CAW frei ' +
        'auf Deutsch neu geschrieben und um eigene Karten ergänzt (weiße Karten 451–528). Dieselbe Lizenz, ' +
        'keine Verbindung zu Geisersoft.',
      'DOWNTIME: Bearbeitung von „Cards Against Downtime“ der Paessler AG (2017, heute Paessler GmbH). ' +
        'Das Original hat keine Lizenz; die Nutzung erfolgt ohne ausdrückliche Zustimmung. ' +
        'Die Zustimmung ist angefragt, bei einer Absage wird das Pack entfernt. Keine Verbindung zu Paessler.',
    ],
    packsMissing: 'Die Liste der Packs ist gerade nicht erreichbar.',
    codeHeading: 'PROGRAMM',
    codeColumns: ['TEIL', 'LIZENZ'],
    // The first row is CAW itself; its license links to the LICENSE file.
    codeRows: [
      ['CAW (ohne Karten)', 'MIT'],
      ['Spielregeln aus der CrossPlay-X4-Firmware', 'MIT'],
      ['uWebSockets, redis-plus-plus', 'Apache-2.0'],
      ['nlohmann/json, doctest', 'MIT'],
      ['libpqxx, hiredis', 'BSD'],
    ],
    codeNote: 'Die Lizenztexte der Bibliotheken liegen im Server-Image unter /usr/share/doc/caw.',
    privacyParagraphs: [
      'Diese Seite braucht kein Konto und setzt keine Cookies. Es gibt kein Tracking und keine Werbung.',
      'Im Browser (localStorage) liegen: eine zufällige Geräte-ID für die Statistik, dein Sitz-Ticket und ' +
        'ggf. der Host-Schlüssel je Session, deine Sprachwahl sowie die Status-Links deiner Feedbacks ' +
        'und die Nummern der Issues, die du mit +1 unterstützt hast. Du kannst sie über die ' +
        'Browser-Einstellungen löschen.',
      'Während einer Session speichert der Server den Spielstand mit deinem Namen in Redis. Er verfällt ' +
        '24 Stunden nach der letzten Aktivität.',
      'Für die Ruhmeshalle speichert der Server in Postgres: Geräte-ID, Name, Wort, Zahl der Spiele, Siege ' +
        'und Runden sowie Siegersätze. Spieler, die 180 Tage nicht gespielt haben, werden gelöscht; es bleiben ' +
        'höchstens die 500 neuesten Siegersätze. Die Geräte-ID wird nie an andere Geräte geschickt.',
      'IP-Adressen werden nicht gespeichert. Für die Begrenzung von Anfragen hält der Server sie kurz im ' +
        'Arbeitsspeicher.',
      'FEEDBACK und KARTE MELDEN speichern in Postgres: deinen Text, ob Fehler, Idee oder welche ' +
        'Karte aus welchem Grund, Version, Build, Browser-Kennung, Bildschirmgröße und Sprache; aus dem ' +
        'Spiel dazu Phase, Runde, Spielerzahl, deine Rolle, die Packs und die letzten Skriptfehler der ' +
        'Seite. Ein +1 speichert nur die Issue-Nummer. Zu jeder Meldung gehört eine Zufallsnummer für den ' +
        'Status-Link; sie steht öffentlich in der Statusliste, verrät aber nichts über dich. ' +
        'Keine Namen, kein Session-Code, keine IP-Adresse, keine Geräte-ID. Nach 180 Tagen wird es dort gelöscht. ' +
        'Text, Version und Browser-Kennung werden außerdem als öffentliches Issue im ' +
        'GitHub-Repository von CAW veröffentlicht; dort gilt der Datenschutz von GitHub.',
      'Verantwortlich ist der Betreiber, siehe Impressum.',
    ],
    imprintMissing: 'Die Betreiberangaben fehlen noch. Vor dem öffentlichen Betrieb web/operator.json ausfüllen.',
    imprintLines: ['Verantwortlich: {0}', 'Anschrift: {1}', 'E-Mail: {2}'],
  },
  en: {
    back: '[ TO THE START PAGE ]',
    licensesTitle: 'LICENSES',
    privacyTitle: 'PRIVACY',
    imprintTitle: 'IMPRINT',
    changelogTitle: 'CHANGES',
    buildLine: 'Running now: version {0}, build {1}.',
    feedbackTitle: 'FEEDBACK',
    feedbackIntro: 'Something broken or an idea? Write it here. You do not need an account.',
    feedbackKind: 'Kind of feedback',
    reportBug: '[ BUG ]',
    suggestIdea: '[ IDEA ]',
    feedbackLabel: 'What happened, or what would you like?',
    feedbackCounter: '{0} / {1} characters',
    feedbackSend: '[ SEND ]',
    feedbackSending: 'Sending …',
    feedbackThanks: 'Thanks, it arrived. It usually shows up as an issue on GitHub within half an hour.',
    feedbackLength: 'Please write {0} to {1} characters.',
    feedbackTooMany: 'Too many messages: each connection can send 3 per hour. Try again later.',
    feedbackFailed: 'Could not be sent. Try again later.',
    feedbackNote: 'Only your text, version {0}, browser, screen size and language are sent. ' +
      'All of it appears publicly as an issue in the CAW repository on GitHub, without a name or IP ' +
      'address. Do not enter names, session codes or contact details. In the game, use ' +
      '≡ → FEEDBACK or REPORT A CARD.',
    reportedOpen: 'OPEN ({0})',
    reportedClosed: 'DONE ({0})',
    reportedNone: 'Nothing.',
    reportedBug: 'BUG',
    reportedIdea: 'IDEA',
    reportedCard: 'CARD',
    reportedDeclined: 'declined',
    reportedCount: '+{0}',
    stateOpen: 'open',
    stateDone: 'done',
    similarHeading: 'ALREADY REPORTED? THEN +1 INSTEAD OF A NEW ONE:',
    voteSend: '[ +1 ]',
    voteCounted: '+1 counted',
    voteTooMany: 'too many, later',
    voteFailed: 'failed',
    ticketSaved: 'Status link (remembered on this device):',
    ticketPending: 'received, issue follows',
    ownHeading: 'YOUR REPORTS',
    packsHeading: 'CARDS',
    packsColumns: ['SETS', 'SOURCE', 'LICENSE'],
    packsNotes: [
      'The cards have their own license, not the one of CAW. Almost all of them go back to Cards Against Humanity.',
      'NC: no commercial use, not even through ads or paid features. ' +
        'SA: anyone who derives their own sets from these cards must share them under CC BY-NC-SA 2.0 as well.',
      'NSFW: Prior99 says GPL-3.0-or-later because it takes the original for GPL. That is wrong; ' +
        'CC BY-NC-SA 2.0 by Cards Against Humanity applies.',
      'CLOUD EDITION: adapted from “Cards Against the Cloud” by Geisersoft (CC BY 4.0), freely rewritten ' +
        'in German by CAW and extended with own cards (white cards 451–528). Same license, ' +
        'not affiliated with Geisersoft.',
      'DOWNTIME: adapted from “Cards Against Downtime” by Paessler AG (2017, now Paessler GmbH). ' +
        'The original has no license; it is used without explicit consent. ' +
        'Consent has been requested; if Paessler declines, the pack is removed. Not affiliated with Paessler.',
    ],
    packsMissing: 'The list of packs cannot be reached right now.',
    codeHeading: 'PROGRAM',
    codeColumns: ['PART', 'LICENSE'],
    // The first row is CAW itself; its license links to the LICENSE file.
    codeRows: [
      ['CAW (without the cards)', 'MIT'],
      ['Game rules from the CrossPlay X4 firmware', 'MIT'],
      ['uWebSockets, redis-plus-plus', 'Apache-2.0'],
      ['nlohmann/json, doctest', 'MIT'],
      ['libpqxx, hiredis', 'BSD'],
    ],
    codeNote: 'The license texts of the libraries are in the server image under /usr/share/doc/caw.',
    privacyParagraphs: [
      'This site needs no account and sets no cookies. There is no tracking and no advertising.',
      'Your browser (localStorage) keeps: a random device id for the statistics, your seat ticket and, if ' +
        'you host, the host key per session, your language, ' +
        'the status links of your feedback and the numbers of the issues you gave a +1. You can delete them in your browser settings.',
      'During a session the server keeps the game state with your name in Redis. It expires 24 hours after ' +
        'the last activity.',
      'For the Wall of Fame the server stores in Postgres: device id, name, word, number of games, wins and ' +
        'rounds, and winning sentences. Players who have not played for 180 days are deleted; at most the 500 ' +
        'newest winning sentences are kept. The device id is never sent to other devices.',
      'IP addresses are not stored. To limit requests the server keeps them briefly in memory.',
      'FEEDBACK and REPORT A CARD store in Postgres: your text, whether it is a bug, an idea or which ' +
        'card for which reason, version, build, browser, screen size and language; from the game also ' +
        'phase, round, number of players, your role, the packs and the page\'s last script errors. ' +
        'A +1 stores only the issue number. Each report gets a random number for its status link; it is ' +
        'public in the status list but says nothing about you. ' +
        'No names, no session code, no IP address, no device id. It is deleted there after 180 days. Text, version and ' +
        'browser are also published as a public issue in the CAW repository on GitHub; ' +
        'GitHub\'s privacy statement applies there.',
      'The operator is responsible, see the imprint.',
    ],
    imprintMissing: 'The operator details are missing. Fill in web/operator.json before going public.',
    imprintLines: ['Responsible: {0}', 'Address: {1}', 'Email: {2}'],
  },
};
