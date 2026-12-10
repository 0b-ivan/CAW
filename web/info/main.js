// The info pages: licenses (with the packs the server has loaded), privacy, imprint,
// changelog and feedback. Which one is shown comes from <body data-page>.
import { texts } from './text.js';
import { fetchBuild, loadChangelog, loadCurrentVersion } from '../changelog.js';
import {
  characters, feedbackMax, feedbackMin, forgetTicket, helpToggle, honeypotField, isTicket, loadReported, ownTickets,
  pageContext, postFeedbackForTicket, rememberTicket, rememberVote, similarOpen, statusUrl, ticketKey, votedIssues,
  withdrawFeedback,
} from '../feedback.js';

const page = document.body.dataset.page;
const content = document.getElementById('content');

function storedLanguage() {
  try {
    return localStorage.getItem('caw.lang');
  } catch {
    return null;
  }
}

const language = storedLanguage() ?? (navigator.language.startsWith('de') ? 'de' : 'en');
const copy = texts[language];
const fill = (template, ...args) => template.replace(/\{(\d+)\}/g, (_, i) => String(args[Number(i)] ?? ''));

function element(tag, text, className) {
  const node = document.createElement(tag);
  node.textContent = text;
  if (className) node.className = className;
  return node;
}

// CC BY-NC-SA and CC BY ask for a link to the license text wherever the cards are passed on.
const licenseUrls = {
  'CC BY-NC-SA 2.0': 'https://creativecommons.org/licenses/by-nc-sa/2.0/',
  'CC BY 4.0': 'https://creativecommons.org/licenses/by/4.0/',
};
const codeLicenseUrl = 'https://github.com/0b-ivan/CAW/blob/main/LICENSE';

function link(text, href) {
  const node = element('a', text);
  node.href = href;
  node.rel = 'noopener';
  return node;
}

// Each cell is a list of nodes or strings.
function table(headings, rows) {
  const node = document.createElement('table');
  node.className = 'info-table';
  const head = document.createElement('tr');
  head.append(...headings.map((heading) => element('th', heading)));
  node.createTHead().append(head);
  const body = node.createTBody();
  for (const cells of rows) {
    const row = body.insertRow();
    for (const cell of cells) row.insertCell().append(...cell);
  }
  return node;
}

// Packs from the same source share rights holder and license, so they share one row.
function groupBySource(packs) {
  const groups = new Map();
  for (const pack of packs) {
    const key = `${pack.rightsHolder}|${pack.license}`;
    if (!groups.has(key)) groups.set(key, { rightsHolder: pack.rightsHolder, license: pack.license, packs: [] });
    groups.get(key).packs.push(pack);
  }
  return [...groups.values()];
}

function packRow(group) {
  // "Basisspiel 1 – Minions mit Genitalherpes" is listed as "Basisspiel 1"; the link leads to the full set.
  const sets = group.packs.flatMap((pack, i) => [...(i ? [', '] : []), link(pack.title.split(' – ')[0], pack.sourceUrl)]);
  const url = licenseUrls[group.license];
  return [sets, [group.rightsHolder], [url ? link(group.license, url) : group.license]];
}

async function licenses() {
  const parts = [element('p', copy.packsHeading, 'eyebrow')];
  try {
    const { packs } = await (await fetch('/api/packs', { cache: 'no-store' })).json();
    parts.push(table(copy.packsColumns, groupBySource(packs).map(packRow)),
               ...copy.packsNotes.map((note) => element('p', note)));
  } catch {
    parts.push(element('p', copy.packsMissing));
  }
  const codeRows = copy.codeRows.map(([part, license], i) =>
    [[part], [i === 0 ? link(license, codeLicenseUrl) : license]]);
  parts.push(element('p', copy.codeHeading, 'eyebrow'), table(copy.codeColumns, codeRows), element('p', copy.codeNote));
  return parts;
}

// '# HEADING' lines become headings; the imprint is one tap away for the operator's address.
function privacy() {
  const parts = copy.privacyParagraphs.map((text) =>
    text.startsWith('# ') ? element('h2', text.slice(2), 'eyebrow') : element('p', text));
  const imprint = element('a', copy.imprintTitle);
  imprint.href = '/impressum.html';
  parts.splice(3, 0, imprint);
  return parts;
}

// The operator's details come from web/operator.json, which every installation fills in.
async function imprint() {
  try {
    const operator = await (await fetch('/operator.json', { cache: 'no-store' })).json();
    if (!operator.name || !operator.address || !operator.email) throw new Error('incomplete');
    const values = [operator.name, operator.address, operator.email];
    return copy.imprintLines.map((line, i) => element('p', fill(line, values[i])));
  } catch {
    return [element('p', copy.imprintMissing)];
  }
}

async function changes() {
  const parts = [];
  const [changelog, build] = await Promise.all([loadChangelog(), fetchBuild()]);
  if (build) parts.push(element('p', fill(copy.buildLine, changelog[0].version, build)));
  for (const entry of changelog) {
    parts.push(element('p', `v${entry.version} · ${entry.date}`, 'eyebrow'));
    const list = document.createElement('ul');
    list.className = 'info-list';
    list.append(...entry[language].map((line) => element('li', line)));
    parts.push(list);
  }
  return parts;
}

function kindButton(kind, text, form) {
  const button = element('button', text);
  button.type = 'button';
  button.dataset.kind = kind;
  button.setAttribute('aria-pressed', String(kind === 'bug'));
  button.addEventListener('click', () => {
    for (const other of form.querySelectorAll('[data-kind]'))
      other.setAttribute('aria-pressed', String(other === button));
  });
  return button;
}

function kindName(kind) {
  return { bug: copy.reportedBug, idea: copy.reportedIdea, card: copy.reportedCard }[kind] ?? copy.reportedIdea;
}

function stateName(item) {
  return { open: copy.stateOpen, done: copy.stateDone, declined: copy.reportedDeclined }[item.state] ?? '';
}

// "FEHLER · title · +2": the title the operator chose, and how many reported it too.
function itemRow(item, ...extra) {
  const row = document.createElement('li');
  row.append(`${kindName(item.kind)} · `, link(item.title, item.url));
  if ((item.reports ?? 1) > 1) row.append(` · ${fill(copy.reportedCount, item.reports)}`);
  row.append(...extra);
  return row;
}

function list(rows) {
  const node = document.createElement('ul');
  node.className = 'info-list';
  node.append(...rows);
  return node;
}

// A +1 is counted on the existing issue instead of opening a new one.
function voteButton(item, version, website) {
  const voted = votedIssues().includes(item.number);
  const button = element('button', voted ? copy.voteCounted : copy.voteSend);
  button.type = 'button';
  button.disabled = voted;
  button.className = 'feedback-vote';
  button.addEventListener('click', async () => {
    button.disabled = true;
    const answer = await postFeedbackForTicket({
      kind: 'vote', issue: String(item.number), text: '', version, website: website.value,
    });
    if (answer.status === 201) rememberVote(item.number);
    const labels = { 201: copy.voteCounted, 429: copy.voteTooMany };
    button.textContent = labels[answer.status] ?? copy.voteFailed;
    button.disabled = answer.status === 201;
  });
  return button;
}

function similarBox(items, version, form) {
  const box = document.createElement('div');
  box.className = 'feedback-similar';
  box.setAttribute('aria-live', 'polite');
  const update = () => {
    const similar = similarOpen(form.elements.text.value, items);
    if (!similar.length) return box.replaceChildren();
    box.replaceChildren(element('p', copy.similarHeading, 'eyebrow'),
      list(similar.map((item) => itemRow(item, ' ', voteButton(item, version, form.elements.website)))));
  };
  let timer = 0;
  form.elements.text.addEventListener('input', () => {
    clearTimeout(timer);
    timer = setTimeout(update, 300);
  });
  return box;
}

function ticketLink(ticket) {
  const url = statusUrl(ticket);
  return link(url, url);
}

async function sendFeedback(form, version, status, submit) {
  const text = form.elements.text.value;
  if (characters(text) < feedbackMin || characters(text) > feedbackMax) {
    status.textContent = fill(copy.feedbackLength, feedbackMin, feedbackMax);
    return;
  }
  submit.disabled = true;
  status.textContent = copy.feedbackSending;
  const answer = await postFeedbackForTicket({
    kind: form.querySelector('[aria-pressed="true"]').dataset.kind,
    text,
    version,
    context: pageContext([['page', 'feedback']]),
    website: form.elements.website.value,
  });
  submit.disabled = false;
  if (answer.status === 201) {
    form.elements.text.value = '';
    form.elements.text.dispatchEvent(new Event('input'));
  }
  const messages = { 201: copy.feedbackThanks, 400: fill(copy.feedbackLength, feedbackMin, feedbackMax),
                     429: copy.feedbackTooMany };
  status.replaceChildren(messages[answer.status] ?? copy.feedbackFailed);
  if (answer.ticket) {
    rememberTicket(answer.ticket);
    status.append(' ', copy.ticketSaved, ' ', ticketLink(answer.ticket));
  }
}

// Two clicks, so a stray tap takes nothing back. The ticket is the only proof there is.
function withdrawButton(ticket, row) {
  const button = element('button', copy.withdraw, 'feedback-withdraw');
  button.type = 'button';
  button.addEventListener('click', async () => {
    if (!button.dataset.armed) {
      button.dataset.armed = 'true';
      button.textContent = copy.withdrawConfirm;
      return;
    }
    button.disabled = true;
    const status = await withdrawFeedback(ticket);
    if (status === 202) {
      forgetTicket(ticket);
      row.replaceChildren(copy.withdrawDone);
      return;
    }
    button.disabled = false;
    button.textContent = status === 429 ? copy.voteTooMany : copy.withdrawFailed;
  });
  return button;
}

// The reports this browser sent, and the one in ?t= when someone opens a status link.
async function ownReports(reported) {
  const asked = new URLSearchParams(location.search).get('t');
  const tickets = [...new Set([...(isTicket(asked) ? [asked] : []), ...ownTickets().reverse()])];
  if (!tickets.length) return [];
  const byNumber = new Map(reported.items.map((item) => [item.number, item]));
  const rows = await Promise.all(tickets.map(async (ticket) => {
    const item = byNumber.get(reported.tickets[await ticketKey(ticket)]);
    const row = item ? itemRow(item, ` · ${stateName(item)}`) : document.createElement('li');
    if (!item) row.append(`${copy.ticketPending} · `, ticketLink(ticket));
    row.append(' ', withdrawButton(ticket, row));
    return row;
  }));
  return [element('p', copy.ownHeading, 'eyebrow'), list(rows), element('p', copy.withdrawNote)];
}

// Written every few minutes from the GitHub issues: titles the operator chose, never visitor text.
function reportedList(items, pending = 0) {
  // Each list folds, so the form stays on top and the page stays short.
  const section = (heading, entries) => {
    const fold = document.createElement('details');
    fold.className = 'feedback-fold';
    fold.append(element('summary', fill(heading, entries.length)));
    if (!entries.length) fold.append(element('p', copy.reportedNone));
    else fold.append(list(entries.map((item) =>
      itemRow(item, item.state === 'declined' ? ` · ${copy.reportedDeclined}` : ''))));
    return [fold];
  };
  const waiting = pending > 0 ? [element('p', fill(copy.reportedPending, pending))] : [];
  const lists = document.createElement('div');
  lists.className = 'feedback-lists';
  lists.append(...section(copy.reportedOpen, items.filter((item) => item.state === 'open')),
               ...section(copy.reportedClosed, items.filter((item) => item.state !== 'open')));
  return [...waiting, lists];
}

// What is sent and where it ends up, behind a "?" like in the game; read before sending.
function noteFold(version) {
  const note = element('p', `${fill(copy.feedbackNote, version)} `);
  note.append(link(copy.privacyTitle, '/datenschutz.html'));
  return helpToggle(copy.feedbackNoteTitle, note);
}

async function feedback() {
  const [currentVersion, build, reported] = await Promise.all([loadCurrentVersion(), fetchBuild(), loadReported()]);
  const version = build ? `${currentVersion} (build ${build})` : currentVersion;
  const form = document.createElement('form');
  form.className = 'feedback-form';
  form.noValidate = true;

  const kinds = document.createElement('div');
  kinds.className = 'info-actions';
  kinds.setAttribute('role', 'group');
  kinds.setAttribute('aria-label', copy.feedbackKind);
  kinds.append(kindButton('bug', copy.reportBug, form), kindButton('idea', copy.suggestIdea, form));

  const label = element('label', copy.feedbackLabel);
  label.htmlFor = 'feedback-text';
  const text = document.createElement('textarea');
  text.id = 'feedback-text';
  text.name = 'text';
  text.className = 'feedback-text';
  text.rows = 8;
  text.required = true;
  const counter = element('p', fill(copy.feedbackCounter, 0, feedbackMax), 'feedback-counter');
  text.addEventListener('input', () => {
    counter.textContent = fill(copy.feedbackCounter, characters(text.value), feedbackMax);
  });

  const submit = element('button', copy.feedbackSend);
  submit.type = 'submit';
  const status = element('p', '', 'feedback-status');
  status.setAttribute('role', 'status');
  form.addEventListener('submit', (event) => {
    event.preventDefault();
    sendFeedback(form, version, status, submit);
  });
  form.append(kinds, label, text, counter, honeypotField());
  form.append(similarBox(reported.items, version, form), noteFold(version), submit, status);
  return [...await ownReports(reported), element('p', copy.feedbackIntro), form,
          ...reportedList(reported.items, reported.pending)];
}

async function start() {
  document.documentElement.lang = language;
  const title = {
    licenses: 'licensesTitle',
    privacy: 'privacyTitle',
    imprint: 'imprintTitle',
    changelog: 'changelogTitle',
    feedback: 'feedbackTitle',
  }[page];
  document.getElementById('title').textContent = copy[title];
  document.title = `C/A/W · ${copy[title]}`;
  document.getElementById('back').textContent = copy.back;
  const render = { licenses, privacy, imprint, changelog: changes, feedback }[page];
  content.replaceChildren(...(await render()));
}

start();
