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
    feedbackThanks: 'Danke, ist angekommen. Als Issue auf GitHub erscheint es, sobald der Betreiber es gelesen und freigegeben hat.',
    feedbackLength: 'Bitte {0} bis {1} Zeichen schreiben.',
    feedbackTooMany: 'Zu viele Nachrichten: pro Anschluss gehen 3 pro Stunde. Versuch es später noch einmal.',
    feedbackFailed: 'Konnte nicht gesendet werden. Versuch es später noch einmal.',
    feedbackNoteTitle: 'Was mitgeschickt wird und wo es landet',
    feedbackNote: 'Mitgeschickt werden nur dein Text, die Version {0}, Browser-Kennung, ' +
      'Bildschirmgröße, Sprache und die letzten Skriptfehler dieser Seite. Nach Freigabe durch ' +
      'den Betreiber erscheint alles öffentlich als Issue im GitHub-Repository von CAW, ohne IP-Adresse. Keine Namen, Session-Codes oder ' +
      'Kontaktdaten eintragen. Im Spiel geht es auch über ≡ → FEEDBACK oder KARTE MELDEN.',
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
    ticketPending: 'eingegangen, wartet auf Freigabe',
    reportedPending: '{0} Meldung(en) warten auf Freigabe.',
    ownHeading: 'DEINE MELDUNGEN',
    withdraw: '[ ZURÜCKZIEHEN ]',
    withdrawConfirm: '[ WIRKLICH ZURÜCKZIEHEN ]',
    withdrawDone: 'Zurückgezogen. Noch nicht veröffentlicht ist die Meldung jetzt gelöscht; ein Issue leert und schließt der nächste Lauf in einigen Minuten.',
    withdrawFailed: 'fehlgeschlagen, später noch einmal',
    withdrawNote: 'Wer den Status-Link hat, kann die Meldung zurückziehen. Gib ihn nicht weiter.',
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
    // Headings are the strings that start with '# '. Keep in step with what the code does.
    privacyParagraphs: [
      'Stand: Dezember 2026. Diese Seite braucht kein Konto. Es gibt kein Tracking, keine Werbung und ' +
        'keine Inhalte von Drittanbietern: Schriften, Skripte und Bilder kommen alle von dieser Seite.',
      '# VERANTWORTLICH',
      'Der Betreiber, siehe Impressum. Dort steht auch die E-Mail-Adresse für alle Fragen und Anträge zum Datenschutz.',
      '# HOSTING UND AUSLIEFERUNG',
      'Der Server steht bei der Hetzner Online GmbH (Deutschland), die ihn in unserem Auftrag betreibt. ' +
        'Jeder Aufruf läuft über Cloudflare, Inc. (USA), ebenfalls in unserem Auftrag: Cloudflare verschlüsselt ' +
        'die Verbindung und wehrt Angriffe ab. Dabei verarbeitet Cloudflare deine IP-Adresse, die aufgerufene ' +
        'Adresse, die Browser-Kennung und den Zeitpunkt. Für die Übermittlung in die USA gilt der ' +
        'Angemessenheitsbeschluss der EU-Kommission (EU-US Data Privacy Framework), unter dem Cloudflare ' +
        'zertifiziert ist. Zur Abwehr von Bots kann Cloudflare ein technisch notwendiges Cookie setzen ' +
        '(__cf_bm, 30 Minuten). CAW selbst setzt keine Cookies und schreibt keine Zugriffsprotokolle. ' +
        'Rechtsgrundlage: Art. 6 Abs. 1 lit. f DSGVO, unser Interesse an einem sicheren Betrieb.',
      '# IN DEINEM BROWSER',
      'Im Speicher deines Browsers (localStorage) liegt nur, was die Seite für dich braucht: dein Sitz-Ticket ' +
        'und ggf. der Host-Schlüssel je Session, damit du nach einem Verbindungsabbruch an deinen Platz ' +
        'zurückkommst; die Einladungsadresse je Session; als Host Kurzwerte (Hashes) der zuletzt gesehenen ' +
        'Karten, damit dein nächster Raum mit anderen Karten startet (sie gehen beim START an den Server, der ' +
        'sie nach dem Austeilen verwirft); deine Sprachwahl; die Status-Links deiner Meldungen ' +
        'und die Nummern der Issues, die du mit +1 unterstützt hast; deine Wahl zur Ruhmeshalle; und nur wenn ' +
        'du die Ruhmeshalle gewählt hast, eine zufällige Geräte-ID, mit der sie deine Spiele zählt. Nichts ' +
        'davon verlässt den Browser, außer wenn du die jeweilige Funktion nutzt. Du kannst alles über die ' +
        'Browser-Einstellungen löschen. Rechtsgrundlage: § 25 Abs. 2 Nr. 2 TDDDG, für die Geräte-ID deine ' +
        'Einwilligung nach § 25 Abs. 1 TDDDG.',
      '# SPIELEN',
      'Während einer Session hält der Server den Spielstand mit deinem Namen und den Karten der Runde in ' +
        'Redis. Er wird 24 Stunden nach der letzten Aktivität gelöscht; tägliche Sicherungskopien werden ' +
        'nach höchstens 3 Tagen gelöscht. Rechtsgrundlage: Art. 6 Abs. 1 lit. b DSGVO, ohne diese Daten ' +
        'gibt es kein Spiel.',
      'Damit der Betreiber weiß, ob CAW gespielt wird, zählt der Server pro Tag drei Summen: gestartete ' +
        'Partien, beendete Partien und Mitspieler. Dazu speichert er keinen Namen, keine IP-Adresse, keine ' +
        'Geräte-ID und keinen Session-Code. Die Summen haben keinen Bezug zu einzelnen Spielern und bleiben ' +
        'dauerhaft gespeichert.',
      '# RUHMESHALLE',
      'Nur wer beim Beitreten das Häkchen „In die Ruhmeshalle“ setzt oder sich im Menü aufnehmen lässt, ' +
        'kommt hinein. Dann speichert der Server in Postgres: Geräte-ID, Name, Wort, Zahl der Spiele, Siege ' +
        'und Runden sowie Siegersätze. Name, Wort, Zahlen und Siegersätze sind öffentlich abrufbar, die ' +
        'Geräte-ID nie. Runden mit eigenen Karten zählen nie. Über ≡ → RUHMESHALLE → MICH AUSTRAGEN ' +
        'löschst du jederzeit alles zu deinem Gerät. Sonst werden Spieler, die 180 Tage nicht gespielt ' +
        'haben, gelöscht; es bleiben höchstens die 500 neuesten Siegersätze. Sicherungskopien werden nach ' +
        'höchstens 14 Tagen gelöscht. Rechtsgrundlage: deine Einwilligung (Art. 6 Abs. 1 lit. a DSGVO), ' +
        'die du mit dem Austragen widerrufst.',
      '# SCHUTZ VOR MISSBRAUCH',
      'Damit niemand die Seite mit Anfragen flutet, zählt der Server Anfragen je IP-Adresse. Die Adresse ' +
        'liegt dafür nur im Arbeitsspeicher und wird vergessen, sobald ihr Kontingent wieder voll ist, ' +
        'spätestens nach gut einer Stunde. Sie wird nie gespeichert. ' +
        'Rechtsgrundlage: Art. 6 Abs. 1 lit. f DSGVO.',
      '# FEEDBACK UND KARTE MELDEN',
      'Gespeichert werden in Postgres: dein Text, ob Fehler, Idee oder welche Karte aus welchem Grund, ' +
        'Version, Build, Browser-Kennung, Bildschirmgröße und Sprache; aus dem Spiel dazu Phase, Runde, ' +
        'Spielerzahl, die Packs und die Art der letzten Skriptfehler der Seite. Was mitgeht, steht ' +
        'vor dem Absenden auf der Seite. Ein +1 speichert nur die Issue-Nummer. Zu jeder Meldung gehört ' +
        'eine Zufallsnummer für den Status-Link. Die öffentliche Statusliste enthält nur ihren Hashwert, ' +
        'denn mit dem Link kannst du die Meldung zurückziehen. Keine IP-Adresse, keine Geräte-ID, kein Session-Code. Nach 180 Tagen wird die ' +
        'Meldung gelöscht, Sicherungskopien nach höchstens 14 weiteren Tagen.',
      'Der Betreiber liest jede Meldung, bevor sie veröffentlicht wird, und gibt sie frei oder löscht sie. ' +
        'Freigegeben werden Text, Karte, Anmerkung, der mitgeschickte Kontext, Version sowie Browser und ' +
        'System ohne Details (etwa „Chrome 158 / macOS“) als öffentliches Issue im GitHub-Repository von CAW ' +
        'veröffentlicht. Gemeldet werden können nur Karten aus öffentlichen Packs, nie die eigenen Karten einer Runde. Empfänger ist GitHub, Inc. (USA), ' +
        'zertifiziert unter dem EU-US Data Privacy Framework. 30 Tage nachdem das Issue geschlossen ist, ' +
        'entfernen wir Kontext, Version und Browser daraus. Auf der Feedback-Seite ziehst du eine Meldung ' +
        'mit ihrem Status-Link jederzeit zurück: Unveröffentlicht wird sie sofort gelöscht, sonst leeren und ' +
        'schließen wir das Issue innerhalb weniger Minuten und löschen es danach von Hand, weil GitHub den ' +
        'Bearbeitungsverlauf aufbewahrt. ' +
        'Rechtsgrundlage: Art. 6 Abs. 1 lit. f DSGVO, unser Interesse, Fehler zu finden und das Spiel ' +
        'nachvollziehbar zu verbessern.',
      '# DEINE RECHTE',
      'Du hast das Recht auf Auskunft, Berichtigung, Löschung, Einschränkung der Verarbeitung und ' +
        'Datenübertragbarkeit (Art. 15 bis 20 DSGVO) und kannst jeder Verarbeitung auf Grundlage von ' +
        'Art. 6 Abs. 1 lit. f widersprechen (Art. 21 DSGVO). Weil es keine Konten gibt, können wir dir ' +
        'Daten nur zuordnen, wenn du etwas mitbringst, das sie verbindet: den Status-Link einer Meldung ' +
        'oder deine Geräte-ID (im Browser unter caw.player). Du kannst dich außerdem bei einer ' +
        'Datenschutz-Aufsichtsbehörde beschweren, etwa der deines Wohnorts (Art. 77 DSGVO).',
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
    feedbackThanks: 'Thanks, it arrived. It shows up as an issue on GitHub once the operator has read and released it.',
    feedbackLength: 'Please write {0} to {1} characters.',
    feedbackTooMany: 'Too many messages: each connection can send 3 per hour. Try again later.',
    feedbackFailed: 'Could not be sent. Try again later.',
    feedbackNoteTitle: 'What is sent and where it ends up',
    feedbackNote: 'Only your text, version {0}, browser, screen size, language and this page\'s last ' +
      'script errors are sent. Once the operator has released it, all of it appears publicly as an ' +
      'issue in the CAW repository on GitHub, without an IP address. Do not enter names, session codes or contact details. In the game, use ' +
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
    ticketPending: 'received, waiting for release',
    reportedPending: '{0} report(s) waiting for release.',
    ownHeading: 'YOUR REPORTS',
    withdraw: '[ WITHDRAW ]',
    withdrawConfirm: '[ REALLY WITHDRAW ]',
    withdrawDone: 'Withdrawn. If it was not published yet, the report is deleted now; an issue is emptied and closed by the next run within a few minutes.',
    withdrawFailed: 'failed, try again later',
    withdrawNote: 'Whoever has the status link can withdraw the report. Do not pass it on.',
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
    // Headings are the strings that start with '# '. Keep in step with what the code does.
    privacyParagraphs: [
      'As of December 2026. This site needs no account. There is no tracking, no advertising and no ' +
        'third-party content: fonts, scripts and images all come from this site.',
      '# RESPONSIBLE',
      'The operator, see the imprint. Its email address is also the one for all privacy questions and requests.',
      '# HOSTING AND DELIVERY',
      'The server is run on our behalf by Hetzner Online GmbH (Germany). Every request passes through ' +
        'Cloudflare, Inc. (USA), also on our behalf: Cloudflare encrypts the connection and fends off ' +
        'attacks. It processes your IP address, the requested address, your browser and the time. Transfers ' +
        'to the USA rely on the EU Commission\'s adequacy decision (EU-US Data Privacy Framework), under which ' +
        'Cloudflare is certified. To fend off bots, Cloudflare may set a strictly necessary cookie ' +
        '(__cf_bm, 30 minutes). CAW itself sets no cookies and writes no access logs. ' +
        'Legal basis: Art. 6(1)(f) GDPR, our interest in running the site securely.',
      '# IN YOUR BROWSER',
      'Your browser\'s storage (localStorage) only holds what the site needs for you: your seat ticket and, ' +
        'if you host, the host key per session, so you get your seat back after losing the connection; the ' +
        'invite address per session; if you host, short values (hashes) of the cards seen last, so your ' +
        'next room starts with other cards (they go to the server at START, which drops them after dealing); ' +
        'your language; the status links of your reports and the numbers of ' +
        'the issues you gave a +1; your Wall of Fame choice; and, only if you chose the Wall of Fame, a ' +
        'random device id it counts your games with. None of it leaves the browser unless you use that ' +
        'feature. You can delete all of it in your browser settings. Legal basis: § 25(2) no. 2 TDDDG, ' +
        'for the device id your consent under § 25(1) TDDDG.',
      '# PLAYING',
      'During a session the server keeps the game state with your name and the round\'s cards in Redis. ' +
        'It is deleted 24 hours after the last activity; daily backups are deleted after 3 days at most. ' +
        'Legal basis: Art. 6(1)(b) GDPR, there is no game without this data.',
      'So the operator knows whether CAW is being played, the server counts three sums per day: matches ' +
        'started, matches finished and players. It stores no name, no IP address, no device id and no ' +
        'session code with them. The sums do not relate to individual players and are kept permanently.',
      '# WALL OF FAME',
      'Only those who tick “Wall of Fame” when joining or add themselves in the menu are in it. Then the ' +
        'server stores in Postgres: device id, name, word, number of games, wins and rounds, and winning ' +
        'sentences. Name, word, numbers and winning sentences are public; the device id never is. Rounds ' +
        'with a room\'s own cards never count. ≡ → WALL OF FAME → REMOVE ME deletes everything about your ' +
        'device at any time. Otherwise players who have not played for 180 days are deleted; at most the ' +
        '500 newest winning sentences are kept. Backups are deleted after 14 days at most. Legal basis: ' +
        'your consent (Art. 6(1)(a) GDPR), which you withdraw by removing yourself.',
      '# PROTECTION FROM ABUSE',
      'So nobody can flood the site, the server counts requests per IP address. The address is only kept ' +
        'in memory for this and forgotten once its allowance is full again, after a little over an hour at ' +
        'most. It is never stored. Legal basis: Art. 6(1)(f) GDPR.',
      '# FEEDBACK AND REPORT A CARD',
      'Stored in Postgres: your text, whether it is a bug, an idea or which card for which reason, version, ' +
        'build, browser, screen size and language; from the game also phase, round, number of players, the ' +
        'packs and the kind of the page\'s last script errors. What goes along is shown on the page before ' +
        'sending. A +1 stores only the issue number. Each report gets a random number for its status link; ' +
        'the public status list only holds its hash, because the link withdraws the report. No IP address, no device id, no ' +
        'session code. The report is deleted after 180 days, backups after at most 14 more days.',
      'The operator reads every report before it is published and releases or deletes it. Once released, ' +
        'text, card, note, the context sent along, version and the browser and system without details ' +
        '(such as “Chrome 158 / macOS”) are published as a public issue in the CAW repository on GitHub. ' +
        'Only cards from public packs can be reported, never a room\'s own cards. The recipient is GitHub, Inc. (USA), certified under the EU-US Data ' +
        'Privacy Framework. 30 days after the issue is closed, we remove context, version and browser from ' +
        'it. On the feedback page you can withdraw a report with its status link at any time: unpublished, ' +
        'it is deleted at once; otherwise we empty and close the issue within minutes and then delete it by ' +
        'hand, because GitHub keeps the edit history. Legal basis: Art. 6(1)(f) GDPR, our interest in finding bugs and ' +
        'improving the game in the open.',
      '# YOUR RIGHTS',
      'You have the right of access, rectification, erasure, restriction and data portability (Art. 15 to ' +
        '20 GDPR) and can object to any processing based on Art. 6(1)(f) (Art. 21 GDPR). As there are no ' +
        'accounts, we can only match data to you if you bring something that links it: the status link of ' +
        'a report or your device id (in the browser under caw.player). You can also complain to a data ' +
        'protection authority, for example the one where you live (Art. 77 GDPR).',
    ],
    imprintMissing: 'The operator details are missing. Fill in web/operator.json before going public.',
    imprintLines: ['Responsible: {0}', 'Address: {1}', 'Email: {2}'],
  },
};
