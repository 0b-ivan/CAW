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
    feedbackIntro: 'Etwas kaputt oder eine Idee? Beides landet als Issue im öffentlichen GitHub-Repository von CAW.',
    reportBug: '[ FEHLER MELDEN ]',
    suggestIdea: '[ IDEE VORSCHLAGEN ]',
    feedbackNote: 'Dafür brauchst du ein GitHub-Konto. Schon beim Öffnen gehen Version, Build und ' +
      'Browser-Kennung in der Adresse an GitHub; öffentlich wird erst, was du dort abschickst. ' +
      'Keine Namen, Session-Codes oder Kontaktdaten eintragen.',
    packsHeading: 'KARTEN',
    packsColumns: ['SETS', 'QUELLE', 'LIZENZ'],
    packsNotes: [
      'Alle Karten gehen auf Cards Against Humanity zurück. Sie stehen unter eigener Lizenz, nicht unter der von CAW.',
      'NC: keine kommerzielle Nutzung, auch nicht über Werbung oder Bezahlfunktionen. ' +
        'SA: Wer aus den Karten eigene Sets ableitet, muss sie ebenfalls unter CC BY-NC-SA 2.0 weitergeben.',
      'NSFW: Prior99 nennt GPL-3.0-or-later auf einer falschen Prämisse; das CAH-Original steht unter CC BY-NC-SA 2.0. ' +
        'Die Rechte an Übersetzungen und Fanbeiträgen sind weiterhin nicht abschließend geklärt.',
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
        'ggf. der Host-Schlüssel je Session sowie deine Sprachwahl. Du kannst sie über die ' +
        'Browser-Einstellungen löschen.',
      'Während einer Session speichert der Server den Spielstand mit deinem Namen in Redis. Er verfällt ' +
        '24 Stunden nach der letzten Aktivität.',
      'Für die Ruhmeshalle speichert der Server in Postgres: Geräte-ID, Name, Wort, Zahl der Spiele, Siege ' +
        'und Runden sowie Siegersätze. Spieler, die 180 Tage nicht gespielt haben, werden gelöscht; es bleiben ' +
        'höchstens die 500 neuesten Siegersätze. Die Geräte-ID wird nie an andere Geräte geschickt.',
      'IP-Adressen werden nicht gespeichert. Für die Begrenzung von Anfragen hält der Server sie kurz im ' +
        'Arbeitsspeicher.',
      'FEEDBACK öffnet ein Formular auf GitHub. Dabei gehen Version, Build und Browser-Kennung in der ' +
        'Adresse an GitHub, auch wenn du nichts abschickst. Was du dort mit deinem GitHub-Konto abschickst, ' +
        'ist öffentlich. Es gilt der Datenschutz von GitHub.',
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
    feedbackIntro: 'Something broken or an idea? Both end up as an issue in the public CAW repository on GitHub.',
    reportBug: '[ REPORT A BUG ]',
    suggestIdea: '[ SUGGEST AN IDEA ]',
    feedbackNote: 'You need a GitHub account for this. Opening the form already sends version, build and ' +
      'browser in the address to GitHub; only what you submit there becomes public. ' +
      'Do not enter names, session codes or contact details.',
    packsHeading: 'CARDS',
    packsColumns: ['SETS', 'SOURCE', 'LICENSE'],
    packsNotes: [
      'All cards go back to Cards Against Humanity. They have their own license, not the one of CAW.',
      'NC: no commercial use, not even through ads or paid features. ' +
        'SA: anyone who derives their own sets from these cards must share them under CC BY-NC-SA 2.0 as well.',
      'NSFW: Prior99 says GPL-3.0-or-later because it takes the original for GPL. That is wrong; ' +
        'CC BY-NC-SA 2.0 by Cards Against Humanity applies.',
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
        'you host, the host key per session, and your language. You can delete them in your browser settings.',
      'During a session the server keeps the game state with your name in Redis. It expires 24 hours after ' +
        'the last activity.',
      'For the Wall of Fame the server stores in Postgres: device id, name, word, number of games, wins and ' +
        'rounds, and winning sentences. Players who have not played for 180 days are deleted; at most the 500 ' +
        'newest winning sentences are kept. The device id is never sent to other devices.',
      'IP addresses are not stored. To limit requests the server keeps them briefly in memory.',
      'FEEDBACK opens a form on GitHub. Version, build and browser go to GitHub in the address, even if ' +
        'you submit nothing. What you submit there with your GitHub account is public. ' +
        'GitHub\'s privacy statement applies.',
      'The operator is responsible, see the imprint.',
    ],
    imprintMissing: 'The operator details are missing. Fill in web/operator.json before going public.',
    imprintLines: ['Responsible: {0}', 'Address: {1}', 'Email: {2}'],
  },
};
