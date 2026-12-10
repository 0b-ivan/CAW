// The ≡ menu: plain rows grouped under GAME, HOST and SESSION, plus the rules
// and players pages for the host. Dangerous rows need a second tap.
import { t, currentLanguage } from './text.js';
import { isRunning, isSeated } from './views.js';
import { shareableSessionUrl } from './invite.js';
import { qrSvg } from './qr.js';
import { editorPage } from './editor.js';
import { suggestPage, reviewPage } from './proposals.js';
import { feedbackPage, flagPage, visibleCards } from './feedback.js';

const $ = (id) => document.getElementById(id);

// The values the X4 offers on its rules screen; the server accepts exactly these.
const RULES = [
  { key: 'hand', label: 'handRule', options: [3, 4, 5, 6, 7, 8, 9, 10] },
  { key: 'rounds', label: 'rounds', options: [3, 5, 8, 10, 12, 15, 20, 30] },
  { key: 'answerSecs', label: 'answerClock', options: [0, 30, 45, 60, 90, 120] },
  { key: 'extensionSecs', label: 'extension', options: [0, 10, 15, 20, 30] },
  { key: 'jurorSecs', label: 'jurorClock', options: [0, 30, 60, 90] },
  { key: 'autoSecs', label: 'autoNext', options: [0, 5, 8, 12] },
];

// The live game can rerender this menu while a keyboard or screenreader user
// is interacting with it. Remember their place before replacing dynamic rows.
function menuFocus(body) {
  const active = document.activeElement;
  if (!body.contains(active)) return null;
  const items = [...body.querySelectorAll('button, a[href], input, textarea')];
  const cursor = active instanceof HTMLTextAreaElement
    ? [active.selectionStart, active.selectionEnd] : null;
  return { id: active.id, index: items.indexOf(active), cursor };
}

function restoreMenuFocus(body, previous) {
  if (!previous) return;
  const items = [...body.querySelectorAll('button, a[href], input, textarea')];
  const target = (previous.id && document.getElementById(previous.id)) || items[previous.index];
  if (!target || target.disabled) return;
  target.focus({ preventScroll: true });
  if (previous.cursor && target instanceof HTMLTextAreaElement) {
    target.setSelectionRange(...previous.cursor);
  }
}

export function renderMenu(app, actions) {
  const menu = $('menu');
  const body = $('menu-body');
  const previous = menuFocus(body);
  const scroll = body.scrollTop;
  menu.hidden = !app.menu.open;
  // A full-screen overlay must not expose controls underneath to VoiceOver
  // or TalkBack. Never inert the menu itself.
  for (const child of $('shell').children) {
    if (child !== menu) child.inert = app.menu.open;
  }
  $('menu-button').setAttribute('aria-expanded', String(app.menu.open));
  if (!app.menu.open) return;
  const hostPage = ['rules', 'players', 'packs', 'cards', 'proposals'].includes(app.menu.page);
  const playerPage = app.menu.page === 'proposal';
  const allowedHost = app.isHost && app.frame;
  const allowedPlayer = isSeated(app) && app.frame?.phase === 'lobby';
  const reviewingOutsideLobby = app.menu.page === 'proposals' && app.frame?.phase !== 'lobby';
  const page = (hostPage && !allowedHost) || (playerPage && !allowedPlayer) ||
    reviewingOutsideLobby ? 'main' : app.menu.page;
  const pages = {
    main: mainPage, rules: rulesPage, players: playersPage, screen: screenPage, packs: packsPage, cards: (app, actions) => editorPage(app, actions, () => backRow(actions)),
    proposal: (app, actions) => suggestPage(app, actions, () => backRow(actions)),
    proposals: (app, actions) => reviewPage(app, actions, () => backRow(actions)),
    fame: famePage,
    feedback: (app, actions) => feedbackPage(app, actions, () => backRow(actions)),
    flag: (app, actions) => flagPage(app, actions, () => backRow(actions)),
  };
  const titles = {
    main: t('sessionCode', app.code), rules: t('rules'), players: t('playersMenu'),
    screen: t('bigScreen'), packs: t('packsMenu'), cards: t('customCards'),
    proposal: t('proposalMenu'), proposals: t('proposalsMenu'), fame: t('fame'),
    feedback: t('feedbackMenu'), flag: t('flagMenu'),
  };
  $('menu-title').textContent = titles[page];
  const samePage = body.dataset.page === page;
  body.replaceChildren(...pages[page](app, actions));
  body.dataset.page = page;
  body.scrollTop = samePage ? scroll : 0;
  if (samePage) restoreMenuFocus(body, previous);
  else if (previous) body.querySelector('button:not(:disabled), a[href]')?.focus({ preventScroll: true });
  if (page === 'proposals' && !app.proposals && !app.proposalLoading) actions.loadProposals();
}

function mainPage(app, actions) {
  return [...gameGroup(app, actions), ...hostGroup(app, actions), ...sessionGroup(app, actions)];
}

function gameGroup(app, actions) {
  const frame = app.frame;
  const rows = [heading('groupGame')];
  if (isSeated(app) && isRunning(frame) && !app.isHost) {
    if (frame.me.pausedByMe) rows.push(row(t('hostResume'), '', () => actions.player('unpause')));
    else if (!frame.pausedBy) rows.push(row(t('hostPause'), '', () => actions.player('pause')));
  }
  if (isSeated(app) && frame.phase === 'lobby')
    rows.push(row(t('proposalMenu'), '›', () => actions.openMenuPage('proposal')));
  // Report from right here: leaving the game to report is what keeps people from reporting.
  if (visibleCards(frame).length) rows.push(row(t('flagMenu'), '›', () => actions.openMenuPage('flag')));
  rows.push(row(t('feedbackMenu'), '›', () => actions.openMenuPage('feedback')));
  const next = currentLanguage() === 'de' ? 'en' : 'de';
  rows.push(row(t('language'), currentLanguage().toUpperCase(), () => actions.setLanguage(next)));
  return rows;
}

function hostGroup(app, actions) {
  const frame = app.frame;
  if (!app.isHost || !frame) return [];
  const rows = [heading('groupHost')];
  const phase = frame.phase;
  if (phase === 'lobby' && frame.players.length >= 3) rows.push(row(t('startRow'), '', () => actions.host('start')));
  if (isRunning(frame)) {
    if (frame.pausedBy) rows.push(row(t('hostResume'), '', () => actions.host('hostUnpause')));
    else rows.push(row(t('hostPause'), '', () => actions.host('hostPause')));
  }
  if (phase === 'playing' && frame.submitted > 0) rows.push(row(t('revealNow'), '', () => actions.host('close')));
  if (frame.clock === 'answers' || frame.clock === 'juror') rows.push(row(t('addTime'), '', () => actions.host('addTime')));
  if (phase === 'playing' || phase === 'judging') rows.push(confirmRow(app, actions, 'abort', t('abortRound'), () => actions.host('abort')));
  rows.push(row(t(frame.locked ? 'unlockLobby' : 'lockLobby'), frame.locked ? t('lobbyLocked') : '',
    () => actions.host(frame.locked ? 'unlock' : 'lock')));
  rows.push(row(t('rules'), '›', () => actions.openMenuPage('rules')));
  if (phase === 'lobby') {
    rows.push(row(t('packsMenu'), String(frame.packs.length), () => actions.openMenuPage('packs')));
    rows.push(row(t('customCards'), '›', () => actions.openMenuPage('cards')));
    rows.push(row(t('proposalsMenu'), '›', () => actions.openMenuPage('proposals')));
  }
  rows.push(row(t('playersMenu'), String(frame.players.length), () => actions.openMenuPage('players')));
  if (isRunning(frame)) rows.push(confirmRow(app, actions, 'end', t('endGame'), () => actions.host('end')));
  if (phase === 'finished') rows.push(row(t('rematchRow'), '', () => actions.host('rematch')));
  return rows;
}

function sessionGroup(app, actions) {
  const rows = [heading('groupSession'), row(t('copyLinkRow'), '', () => actions.copyLink())];
  if (typeof navigator.share === 'function') rows.push(row(t('shareRow'), '', () => actions.share()));
  rows.push(row(t('bigScreen'), '›', () => actions.openMenuPage('screen')));
  rows.push(row(t('fame'), '›', () => actions.openMenuPage('fame')));
  rows.push(linkRow(t('homeRow'), '/'));
  // In a new tab, so the game keeps running while someone reads them.
  rows.push(linkRow(t('privacyLink'), '/datenschutz.html', true));
  rows.push(linkRow(t('imprintLink'), '/impressum.html', true));
  return rows;
}

function linkRow(label, href, newTab = false) {
  const link = document.createElement('a');
  link.className = 'menu-row';
  link.href = href;
  if (newTab) {
    link.target = '_blank';
    link.rel = 'noopener';
  }
  link.append(cell(label), cell(newTab ? '↗' : ''));
  return link;
}

// --- Rules ---

function rulesPage(app, actions) {
  const settings = app.frame.settings;
  const rows = [backRow(actions)];
  for (const rule of RULES) {
    const locked = (rule.key === 'rounds' || rule.key === 'hand') && app.frame.phase !== 'lobby';
    rows.push(stepperRow(rule, settings[rule.key], locked, (value) => actions.changeSettings({ [rule.key]: value })));
  }
  rows.push(row(t('randoRule'), t(settings.rando ? 'on' : 'off'), () => actions.changeSettings({ rando: !settings.rando })));
  if (app.frame.phase !== 'lobby') rows.push(note(t('handAndRoundsLocked')));
  return rows;
}

function optionText(rule, value) {
  if (rule.key === 'rounds' || rule.key === 'hand') return String(value);
  return value === 0 ? t('off') : t('seconds', value);
}

function stepperRow(rule, value, locked, onChange) {
  const index = rule.options.indexOf(value);
  const line = document.createElement('div');
  line.className = 'menu-row stepper';
  const label = cell(t(rule.label));
  const fewer = stepButton('‹', 'fewer', locked || index <= 0, () => onChange(rule.options[index - 1]));
  const shown = cell(optionText(rule, value));
  shown.className = 'stepper-value';
  const more = stepButton('›', 'more', locked || index >= rule.options.length - 1, () => onChange(rule.options[index + 1]));
  line.append(label, fewer, shown, more);
  return line;
}

function stepButton(symbol, labelKey, disabled, onClick) {
  const button = document.createElement('button');
  button.type = 'button';
  button.className = 'mini step';
  button.textContent = `[${symbol}]`;
  button.setAttribute('aria-label', t(labelKey));
  button.disabled = disabled;
  button.addEventListener('click', onClick);
  return button;
}

// --- Big screen link: a QR for the TV's browser, or copy and open it on a laptop ---

function screenPage(app, actions) {
  const baseUrl = shareableSessionUrl(app.code);
  if (!baseUrl) return [backRow(actions), note(t('inviteAddressNeeded'))];
  const url = `${baseUrl}/screen`;
  const qr = document.createElement('div');
  qr.className = 'qr menu-qr';
  qr.append(qrSvg(url, t('screenQrLabel')));
  const link = document.createElement('p');
  link.className = 'share-url';
  link.textContent = url.replace(/^https?:\/\//, '');
  const buttons = document.createElement('div');
  buttons.className = 'share-buttons';
  const copy = document.createElement('button');
  copy.type = 'button';
  copy.textContent = t('copyScreenLink');
  copy.addEventListener('click', () => actions.copyText(url));
  const open = document.createElement('a');
  open.className = 'button';
  open.href = url;
  open.target = '_blank';
  open.rel = 'noopener';
  open.textContent = t('openScreen');
  buttons.append(copy, open);
  return [backRow(actions), note(t('bigScreenText')), qr, link, buttons];
}

// --- Packs: a toggle per pack, in the lobby only ---

const MIX = 'mix-';
const MAX_PACKS = 16; // PackLibrary::kMaxPacks on the server

function packsPage(app, actions) {
  const rows = [backRow(actions)];
  if (!app.catalog) {
    actions.loadCatalog();
    return [...rows, note(t('packsLoading'))];
  }
  const chosen = app.frame.packs.map((pack) => pack.id);
  if (chosen.some((id) => id.startsWith('custom-')) && !app.editor && !app.editorLoading)
    actions.loadCards();
  const locked = app.frame.phase !== 'lobby';
  rows.push(note(t(locked ? 'packsLobbyOnly' : 'packsHint')));
  const available = [...app.catalog];
  const own = app.editor?.id && !available.some((pack) => pack.id === app.editor.id)
    ? { id: app.editor.id, title: t('customCards'), prompts: app.editor.prompts.length, answers: app.editor.answers.length }
    : null;
  if (own) available.push(own);
  const awsPacks = available.filter((pack) => pack.awsMode);
  if (awsPacks.length) rows.push(...awsModeRows(app, actions, available, awsPacks, locked));
  if (!app.frame.awsMode) {
    for (const pack of available) rows.push(packRow(pack, pack.id, chosen, available, actions, locked));
    return rows;
  }
  for (const pack of awsPacks) rows.push(packRow(pack, pack.id, chosen, available, actions, locked));
  rows.push(heading('mixHeading'), note(t('mixHint')));
  for (const pack of available.filter((p) => !p.awsMode && !p.id.startsWith('custom-'))) {
    const line = packRow(pack, MIX + pack.id, chosen, available, actions, locked);
    line.lastChild.textContent = t('mixCards', pack.mixable);
    if (!pack.mixable) line.disabled = true;
    rows.push(line);
  }
  return rows;
}

// One switch that swaps the whole choice: all AWS mode packs, or the room's usual default.
function awsModeRows(app, actions, available, awsPacks, locked) {
  const on = !!app.frame.awsMode;
  const usual = available.filter((pack) => pack.defaultSelected && !pack.awsMode).map((pack) => pack.id);
  const fallback = available.find((pack) => !pack.awsMode && pack.answers > 0)?.id;
  const next = on ? (usual.length ? usual : [fallback]) : awsPacks.map((pack) => pack.id);
  const line = row(t('awsMode'), t(on ? 'awsModeOn' : 'awsModeOff'), () => actions.choosePacks(next.slice(0, MAX_PACKS)));
  line.setAttribute('aria-pressed', String(on));
  line.disabled = locked || !next[0];
  return [line, note(t('awsModeHint'))];
}

function packRow(pack, id, chosen, available, actions, locked) {
  const on = chosen.includes(id);
  const next = on ? chosen.filter((other) => other !== id) : [...chosen, id];
  const line = row(pack.title, t('packCards', pack.prompts, pack.answers), () => actions.choosePacks(next));
  line.setAttribute('aria-pressed', String(on));
  // A choice without answer cards could not deal a hand; the server would refuse it too.
  // Mixed packs ("mix-…") bring prompts only.
  const answers = available.filter((p) => next.includes(p.id)).reduce((sum, p) => sum + p.answers, 0);
  line.disabled = locked || next.length === 0 || next.length > MAX_PACKS || answers === 0;
  return line;
}

// --- Wall of Fame: eight players per page, then the latest winning sentences ---

const FAME_PAGE = 8;

function famePage(app, actions) {
  const rows = [backRow(actions)];
  if (actions.fameChosen())
    rows.push(confirmRow(app, actions, 'leaveFame', t('fameLeave'), () => actions.leaveFame()));
  else rows.push(row(t('fameJoin'), '', () => actions.joinFame()));
  if (app.fameNote) rows.push(note(app.fameNote));
  if (!app.fame) {
    actions.loadFame();
    return [...rows, note(t('fameLoading'))];
  }
  const players = app.fame.players;
  if (!players.length) return [...rows, note(t('fameEmpty'))];
  const pages = Math.ceil(players.length / FAME_PAGE);
  const page = Math.min(app.famePage, pages - 1);
  for (const player of players.slice(page * FAME_PAGE, (page + 1) * FAME_PAGE)) {
    const line = document.createElement('div');
    line.className = 'menu-row fame-row';
    line.append(cell(`${player.name}·${player.word}`), cell(t('fameStats', player.wins, player.rounds, player.games)));
    rows.push(line);
  }
  if (pages > 1) rows.push(pager(page, pages, actions));
  rows.push(heading('fameLines'));
  for (const line of app.fame.lines.slice(0, 5)) rows.push(note(`${line.name}·${line.word}: ${line.sentence}`));
  return rows;
}

function pager(page, pages, actions) {
  const line = document.createElement('div');
  line.className = 'menu-row stepper';
  const shown = cell(t('pageOf', page + 1, pages));
  shown.className = 'stepper-value';
  line.append(cell(''), stepButton('‹', 'previous', page === 0, () => actions.turnFamePage(page - 1)), shown,
    stepButton('›', 'nextPage', page >= pages - 1, () => actions.turnFamePage(page + 1)));
  return line;
}

// --- Players ---

function playersPage(app, actions) {
  const rows = [backRow(actions)];
  if (!app.frame.players.length) rows.push(note(t('noPlayers')));
  for (const player of app.frame.players) {
    const label = `${player.name}${player.connected ? '' : t('offlineMark')} · ${player.points}`;
    rows.push(confirmRow(app, actions, `kick-${player.seat}`, label, () => actions.kick(player.seat), t('remove')));
  }
  return rows;
}

// --- Building blocks ---

function heading(key) {
  const element = document.createElement('p');
  element.className = 'eyebrow menu-heading';
  element.textContent = t(key);
  return element;
}

function note(text) {
  const element = document.createElement('p');
  element.className = 'menu-note';
  element.textContent = text;
  return element;
}

function cell(text) {
  const span = document.createElement('span');
  span.textContent = text;
  return span;
}

function row(label, value, onClick) {
  const button = document.createElement('button');
  button.type = 'button';
  button.className = 'menu-row';
  button.append(cell(label), cell(value));
  button.addEventListener('click', onClick);
  return button;
}

// First tap arms the row and asks for a second one within three seconds.
function confirmRow(app, actions, key, label, onConfirm, value = '') {
  const armed = app.armed === key;
  const button = row(label, armed ? t('tapAgain') : value, () => actions.confirmTwice(key, onConfirm));
  button.setAttribute('aria-pressed', String(armed));
  return button;
}

function backRow(actions) {
  // The arrow points where the row goes, on the side it goes to.
  const button = row(`‹ ${t('backRow')}`, '', () => actions.openMenuPage('main'));
  button.classList.add('menu-back');
  return button;
}
