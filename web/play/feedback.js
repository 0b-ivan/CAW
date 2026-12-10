// FEEDBACK and REPORT A CARD in the ≡ menu: report without leaving the game. The context
// that goes along is shown on the page before sending; it never holds a code or a name.
import { t } from './text.js';
import { characters, feedbackMax, feedbackMin, helpToggle, honeypotField, statusUrl } from '../feedback.js';

const REASONS = ['typo', 'grammar', 'harsh', 'other'];

function node(tag, className, text) {
  const item = document.createElement(tag);
  if (className) item.className = className;
  if (text !== undefined) item.textContent = text;
  return item;
}

function choice(text, pressed, onClick) {
  const item = node('button', 'mini feedback-choice', text);
  item.type = 'button';
  item.setAttribute('aria-pressed', String(pressed));
  item.addEventListener('click', onClick);
  return item;
}

// The answer, and after sending the status link; it opens in a new tab so the game stays.
function status(draft) {
  const item = node('p', 'feedback-status');
  item.setAttribute('role', 'status');
  if (!draft.status) return item;
  item.append(draft.status);
  if (!draft.ticket) return item;
  const link = node('a', 'feedback-ticket', t('feedbackTicket'));
  link.href = statusUrl(draft.ticket);
  link.target = '_blank';
  link.rel = 'noopener';
  item.append(' ', link);
  return item;
}

// Label, text box and a live character count; typing never re-renders the menu.
function textArea(id, label, draft, max) {
  const caption = node('label', 'eyebrow feedback-label', label);
  caption.htmlFor = id;
  const input = node('textarea', 'editor-input feedback-input');
  input.id = id;
  input.rows = 5;
  input.maxLength = max;
  input.value = draft.text;
  const counter = node('p', 'feedback-counter');
  const count = () => (counter.textContent = t('feedbackCounter', characters(input.value), max));
  count();
  input.addEventListener('input', () => {
    draft.text = input.value;
    count();
  });
  return [caption, input, counter];
}

function sendButton(text, draft, disabled, onClick) {
  const send = node('button', 'feedback-send', draft.sending ? t('feedbackSending') : text);
  send.type = 'button';
  send.disabled = draft.sending || disabled;
  send.setAttribute('aria-busy', String(draft.sending));
  send.addEventListener('click', onClick);
  return send;
}

// The form, in one column that stays readable on wide screens.
function panel(...children) {
  const item = node('div', 'feedback-panel');
  item.append(...children);
  return item;
}

// What is sent and the send button sit together at the bottom, in thumb reach.
function sendArea(...children) {
  const item = node('div', 'feedback-panel menu-actions');
  item.append(...children);
  return item;
}

// Behind a "?": where it goes public, then exactly what is sent along. Never a code or a name.
function aboutSending(publicKey, context) {
  const toggle = helpToggle(t('feedbackContext'), node('p', 'menu-note', t(publicKey)),
    node('p', 'eyebrow', t('feedbackContext')), node('pre', 'feedback-sent', context));
  // Next to the send button the "?" carries its label, so it never stands alone.
  toggle.querySelector('summary').append(node('span', 'help-label', t('feedbackContext')));
  return toggle;
}

export function feedbackPage(app, actions) {
  const draft = app.feedbackDraft;
  const kinds = node('div', 'proposal-actions');
  kinds.setAttribute('role', 'group');
  kinds.setAttribute('aria-label', t('feedbackKind'));
  for (const kind of ['bug', 'idea'])
    kinds.append(choice(t(kind === 'bug' ? 'feedbackBug' : 'feedbackIdea'), draft.kind === kind,
      () => actions.setFeedbackDraft({ kind })));
  return [panel(node('p', 'eyebrow feedback-label', t('feedbackKind')), kinds,
    ...textArea('feedback-text', t('feedbackLabel'), draft, feedbackMax), honeypotField()),
  sendArea(aboutSending('feedbackPublic', actions.feedbackContext()),
    sendButton(t('feedbackSend'), draft, false, actions.sendFeedback), status(draft))];
}

// Every card this phone shows right now: the black card, the own hand, the played answers.
export function visibleCards(frame) {
  if (!frame) return [];
  const cards = [];
  if (frame.prompt) cards.push(frame.prompt);
  cards.push(...(frame.me?.hand ?? []));
  for (const play of frame.plays ?? []) cards.push(...(play.cards ?? []));
  return [...new Set(cards.filter((card) => typeof card === 'string' && card.trim()))];
}

export function flagPage(app, actions) {
  const draft = app.flagDraft;
  const rows = [];
  if (draft.card === null) {
    const cards = visibleCards(app.frame);
    rows.push(node('p', 'menu-note', t(cards.length ? 'flagPick' : 'flagNone')));
    for (const card of cards) {
      const item = node('button', 'menu-row flag-card', card);
      item.type = 'button';
      item.addEventListener('click', () => actions.setFlagDraft({ card, status: '', ticket: null }));
      rows.push(item);
    }
    if (draft.status) rows.push(panel(status(draft)));
    return rows;
  }
  const reasons = node('div', 'proposal-actions');
  reasons.setAttribute('role', 'group');
  reasons.setAttribute('aria-label', t('flagReason'));
  for (const reason of REASONS)
    reasons.append(choice(t(`flag_${reason}`), draft.reason === reason,
      () => actions.setFlagDraft({ reason })));
  const other = node('button', 'mini', t('flagOther'));
  other.type = 'button';
  other.addEventListener('click', () => actions.setFlagDraft({ card: null, reason: null, status: '', ticket: null }));
  rows.push(panel(node('p', 'proposal-content', draft.card), other,
    node('p', 'eyebrow feedback-label', t('flagReason')), reasons,
    ...textArea('flag-text', t('flagNote'), draft, 500), honeypotField()),
    sendArea(aboutSending('flagPublic', actions.feedbackContext()),
      sendButton(t('flagSend'), draft, draft.reason === null, actions.sendCardReport), status(draft)));
  return rows;
}

// What the visitor typed is checked here as well as on the server.
export function feedbackLengthOk(text) {
  return characters(text) >= feedbackMin && characters(text) <= feedbackMax;
}
