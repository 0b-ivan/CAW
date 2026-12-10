// The info pages: licenses (with the packs the server has loaded), privacy, imprint,
// changelog and feedback. Which one is shown comes from <body data-page>.
import { texts } from './text.js';
import { changelog, currentVersion, fetchBuild } from '../changelog.js';

// Issue forms live in .github/ISSUE_TEMPLATE; their labels sort reports into bug and enhancement.
const issuesUrl = 'https://github.com/0b-ivan/CAW/issues/new';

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

// CC BY-NC-SA asks for a link to the license text wherever the cards are passed on.
const licenseUrls = { 'CC BY-NC-SA 2.0': 'https://creativecommons.org/licenses/by-nc-sa/2.0/' };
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

// Only fields the reporter can see and edit on GitHub; opening the link sends them to GitHub.
function issueLink(template, text, version) {
  const url = new URL(issuesUrl);
  url.searchParams.set('template', template);
  url.searchParams.set('version', version);
  url.searchParams.set('browser', navigator.userAgent);
  const link = element('a', text, 'button');
  link.href = url.href;
  link.target = '_blank';
  link.rel = 'noopener';
  return link;
}

async function feedback() {
  const build = await fetchBuild();
  const version = build ? `${currentVersion} (build ${build})` : currentVersion;
  const actions = document.createElement('div');
  actions.className = 'info-actions';
  actions.append(issueLink('bug_report.yml', copy.reportBug, version),
                 issueLink('feature_request.yml', copy.suggestIdea, version));
  return [element('p', copy.feedbackIntro), actions, element('p', copy.feedbackNote)];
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
