// The info pages: licenses (with the packs the server has loaded), privacy, imprint,
// changelog and feedback. Which one is shown comes from <body data-page>.
import { texts } from './text.js';
import { changelog, currentVersion, fetchBuild } from '../changelog.js';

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

function privacy() {
  return copy.privacyParagraphs.map((text) => element('p', text));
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
  const build = await fetchBuild();
  if (build) parts.push(element('p', fill(copy.buildLine, currentVersion, build)));
  for (const entry of changelog) {
    parts.push(element('p', `v${entry.version} · ${entry.date}`, 'eyebrow'));
    const list = document.createElement('ul');
    list.className = 'info-list';
    list.append(...entry[language].map((line) => element('li', line)));
    parts.push(list);
  }
  return parts;
}

// The server counts characters the same way and rejects anything outside these limits.
const feedbackMin = 10;
const feedbackMax = 4000;
const characters = (text) => [...text.trim()].length;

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

// Bots fill every field they find; people never see this one.
function honeypot() {
  const wrapper = document.createElement('div');
  wrapper.className = 'feedback-trap';
  wrapper.setAttribute('aria-hidden', 'true');
  const input = document.createElement('input');
  input.name = 'website';
  input.tabIndex = -1;
  input.autocomplete = 'off';
  wrapper.append(element('label', 'Website'), input);
  return wrapper;
}

async function sendFeedback(form, version, status, submit) {
  const text = form.elements.text.value;
  if (characters(text) < feedbackMin || characters(text) > feedbackMax) {
    status.textContent = fill(copy.feedbackLength, feedbackMin, feedbackMax);
    return;
  }
  submit.disabled = true;
  status.textContent = copy.feedbackSending;
  const body = {
    kind: form.querySelector('[aria-pressed="true"]').dataset.kind,
    text,
    version,
    browser: navigator.userAgent.slice(0, 512),
    website: form.elements.website.value,
  };
  try {
    const response = await fetch('/api/feedback', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(body),
    });
    if (response.status === 201) {
      form.elements.text.value = '';
      form.elements.text.dispatchEvent(new Event('input'));
      status.textContent = copy.feedbackThanks;
    } else if (response.status === 429) {
      status.textContent = copy.feedbackTooMany;
    } else if (response.status === 400) {
      status.textContent = fill(copy.feedbackLength, feedbackMin, feedbackMax);
    } else {
      status.textContent = copy.feedbackFailed;
    }
  } catch {
    status.textContent = copy.feedbackFailed;
  } finally {
    submit.disabled = false;
  }
}

// Written every few minutes from the GitHub issues: titles the operator chose, never visitor text.
async function reportedList() {
  let items = [];
  try {
    const response = await fetch('/feedback-status.json', { cache: 'no-store' });
    if (response.ok) items = (await response.json()).items ?? [];
  } catch {
    // No list yet: show it as empty.
  }
  const section = (heading, entries) => {
    const parts = [element('p', fill(heading, entries.length), 'eyebrow')];
    if (!entries.length) return [...parts, element('p', copy.reportedNone)];
    const list = document.createElement('ul');
    list.className = 'info-list';
    for (const item of entries) {
      const row = document.createElement('li');
      const state = item.state === 'declined' ? ` · ${copy.reportedDeclined}` : '';
      row.append(`${item.kind === 'bug' ? copy.reportedBug : copy.reportedIdea} · `,
                 link(item.title, item.url), state);
      list.append(row);
    }
    return [...parts, list];
  };
  return [...section(copy.reportedOpen, items.filter((item) => item.state === 'open')),
          ...section(copy.reportedClosed, items.filter((item) => item.state !== 'open'))];
}

async function feedback() {
  const build = await fetchBuild();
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
  form.append(kinds, label, text, counter, honeypot(), submit, status);
  return [element('p', copy.feedbackIntro), form, element('p', fill(copy.feedbackNote, version)),
          ...(await reportedList())];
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
