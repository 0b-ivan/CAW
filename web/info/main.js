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

async function licenses() {
  const parts = [element('p', copy.packsHeading, 'eyebrow')];
  try {
    const { packs } = await (await fetch('/api/packs', { cache: 'no-store' })).json();
    const list = document.createElement('ul');
    list.className = 'info-list';
    for (const pack of packs) {
      const item = element('li', fill(copy.packLine, pack.title, pack.license, pack.rightsHolder) + ' ');
      const source = element('a', pack.sourceUrl.replace(/^https?:\/\//, '').split('/')[0]);
      source.href = pack.sourceUrl;
      source.rel = 'noopener';
      item.append(source);
      list.append(item);
    }
    parts.push(list, element('p', copy.packsNote));
  } catch {
    parts.push(element('p', copy.packsMissing));
  }
  parts.push(element('p', copy.codeHeading, 'eyebrow'), ...copy.codeLines.map((line) => element('p', line)));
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

// Only fields the reporter can see and edit on GitHub are filled in; nothing is sent from here.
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
