// Sending feedback, shared by the feedback page and the game. Only what the visitor typed
// and what the page shows them beforehand leaves the browser: never a session code or name.

// The server counts characters the same way and rejects anything outside these limits.
export const feedbackMin = 10;
export const feedbackMax = 4000;
export const characters = (text) => [...text.trim()].length;

const MAX_ERRORS = 5;
const recentErrors = [];

// The message up to the first quote. Browsers quote data in their messages, such as
// `Unexpected token 'x', "{"name":"Lea"…" is not valid JSON`, and that data can hold
// player names. What kind of error it was is enough to find the bug.
export function errorKind(message) {
  return String(message).split(/["'`“”„‚‘’«»]/)[0].trim() || 'error';
}

// Keeps the last few script errors of this page for a bug report. `scrub` removes what
// must not leave the browser, such as the session code.
export function watchErrors(scrub = (text) => text) {
  const remember = (text) => {
    recentErrors.push(scrub(String(text)).replace(/\s+/g, ' ').slice(0, 200));
    if (recentErrors.length > MAX_ERRORS) recentErrors.shift();
  };
  addEventListener('error', (event) => {
    const where = event.filename ? ` (${event.filename.replace(location.origin, '')}:${event.lineno})` : '';
    remember(`${errorKind(event.message)}${where}`);
  });
  addEventListener('unhandledrejection', (event) =>
    remember(`unhandled: ${errorKind(event.reason?.message ?? event.reason)}`));
}

// Lines of `key: value`, shown on the page before sending and sent as they are shown.
export function pageContext(lines = []) {
  const screen = `${innerWidth}x${innerHeight} @${devicePixelRatio}x`;
  const base = [
    ['viewport', screen],
    ['language', document.documentElement.lang],
    ['online', String(navigator.onLine)],
  ];
  const errors = recentErrors.map((error, i) => [`error ${i + 1}`, error]);
  return [...lines, ...base, ...errors].map(([key, value]) => `${key}: ${value}`).join('\n');
}

// Bots fill every field they find; people never see this one. Password managers skip it.
export function honeypotField() {
  const wrapper = document.createElement('div');
  wrapper.className = 'feedback-trap';
  wrapper.setAttribute('aria-hidden', 'true');
  const label = document.createElement('label');
  label.textContent = 'Website';
  const input = document.createElement('input');
  input.name = 'website';
  input.tabIndex = -1;
  input.autocomplete = 'off';
  input.dataset.lpignore = 'true';
  input.setAttribute('data-1p-ignore', '');
  wrapper.append(label, input);
  return wrapper;
}

// The HTTP status (201 sent, 400 invalid, 422 card not public, 429 too many, 503 not stored, 0 no answer) and the
// answer's ticket, or null; the ticket looks up the status later.
export async function postFeedbackForTicket(body) {
  try {
    const response = await fetch('/api/feedback', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ browser: navigator.userAgent.slice(0, 512), ...body }),
    });
    const ticket = response.status === 201 ? (await response.json()).ticket : null;
    return { status: response.status, ticket: typeof ticket === 'string' ? ticket : null };
  } catch {
    return { status: 0, ticket: null };
  }
}

// Takes a report back: unread it is deleted at once, an issue is emptied by the next workflow run.
// 202 accepted (also for an unknown ticket), 429 too many, 503 not stored, 0 no answer.
export async function withdrawFeedback(ticket) {
  try {
    const response = await fetch('/api/feedback/withdraw', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ ticket }),
    });
    return response.status;
  } catch {
    return 0;
  }
}

// --- What was reported: the list the issue workflow writes every few minutes ---

// The list names tickets by their SHA-256 only, because a ticket withdraws its report.
// Null without crypto.subtle (plain http off localhost): the report then shows as waiting.
export async function ticketKey(ticket) {
  if (!globalThis.crypto?.subtle) return null;
  const digest = await crypto.subtle.digest('SHA-256', new TextEncoder().encode(ticket));
  return [...new Uint8Array(digest)].map((byte) => byte.toString(16).padStart(2, '0')).join('');
}

export async function loadReported() {
  try {
    const response = await fetch('/feedback-status.json', { cache: 'no-store' });
    if (!response.ok) return { items: [], tickets: {}, pending: 0 };
    const status = await response.json();
    return { items: status.items ?? [], tickets: status.tickets ?? {}, pending: Number(status.pending) || 0 };
  } catch {
    return { items: [], tickets: {}, pending: 0 };
  }
}

// Words that say nothing about the problem itself, including the default issue titles.
const COMMON = new Set(['feedback', 'website', 'spiel', 'game', 'karte', 'card', 'wenn', 'when',
  'dann', 'then', 'nicht', 'aber', 'this', 'that', 'with', 'eine', 'einen', 'einem', 'einer',
  'oder', 'auch', 'noch', 'kann', 'geht', 'does', 'have', 'from', 'aus', 'dem', 'der', 'die', 'das']);

function words(text) {
  return new Set((text.toLowerCase().match(/[\p{L}\p{N}]+/gu) ?? [])
    .filter((word) => word.length >= 4 && !COMMON.has(word)));
}

// Up to three open entries whose title shares words with what is being typed.
export function similarOpen(text, items) {
  const typed = words(text);
  if (!typed.size) return [];
  return items
    .filter((item) => item.state === 'open')
    .map((item) => ({ item, score: [...words(item.title)].filter((word) => typed.has(word)).length }))
    .filter(({ score }) => score > 0)
    .sort((a, b) => b.score - a.score)
    .slice(0, 3)
    .map(({ item }) => item);
}

// --- This browser's own reports and +1, kept in localStorage only ---

const TICKETS = 'caw.feedbackTickets';
const VOTES = 'caw.feedbackVotes';
const KEEP = 20;

function stored(key) {
  try {
    const value = JSON.parse(localStorage.getItem(key) ?? '[]');
    return Array.isArray(value) ? value : [];
  } catch {
    return [];
  }
}

function store(key, values) {
  try {
    localStorage.setItem(key, JSON.stringify(values.slice(-KEEP)));
  } catch {
    // Private mode: the status link still works, it is just not remembered.
  }
}

export const isTicket = (value) => typeof value === 'string' && /^[0-9a-f]{16}$/.test(value);
export const ownTickets = () => stored(TICKETS).filter(isTicket);
export const rememberTicket = (ticket) => isTicket(ticket) && store(TICKETS, [...ownTickets().filter((t) => t !== ticket), ticket]);
export const forgetTicket = (ticket) => store(TICKETS, ownTickets().filter((t) => t !== ticket));
export const votedIssues = () => stored(VOTES).filter(Number.isInteger);
export const rememberVote = (issue) => store(VOTES, [...votedIssues().filter((n) => n !== issue), issue]);
export const statusUrl = (ticket) => `${location.origin}/feedback.html?t=${ticket}`;

// A small "?" that folds out an explanation: what is sent and where it goes.
// The same look as the card sources in the lobby; the label is for screen readers.
export function helpToggle(label, ...children) {
  const toggle = document.createElement('details');
  toggle.className = 'help-toggle';
  const summary = document.createElement('summary');
  summary.setAttribute('aria-label', label);
  const mark = document.createElement('span');
  mark.setAttribute('aria-hidden', 'true');
  mark.textContent = '?';
  summary.append(mark);
  const body = document.createElement('div');
  body.className = 'help-body';
  body.append(...children);
  toggle.append(summary, body);
  return toggle;
}
