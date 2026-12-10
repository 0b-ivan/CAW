// FEEDBACK and REPORT A CARD in the ≡ menu: report without leaving the game. The context
// that goes along is shown on the page before sending; it never holds a code or a name.
import { t } from './text.js';
import { characters, feedbackMax, feedbackMin, honeypotField, statusUrl } from '../feedback.js';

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
  const item = node('p', 'menu-note', draft.status);
  item.setAttribute('role', 'status');
  if (!draft.ticket) return item;
  const link = node('a', 'feedback-ticket', t('feedbackTicket'));
  link.href = statusUrl(draft.ticket);
  link.target = '_blank';
  link.rel = 'noopener';
  item.append(' ', link);
  return item;
}

function textArea(id, label, draft, max) {
  const caption = node('label', 'eyebrow', label);
  caption.htmlFor = id;
  const input = node('textarea', 'editor-input');
  input.id = id;
  input.rows = 4;
  input.maxLength = max;
  input.value = draft.text;
  input.addEventListener('input', () => (draft.text = input.value));
  return [caption, input];
}

// "page: game · phase: playing · …": exactly what is sent, shown before sending.
function contextNote(context) {
  const details = node('details', 'feedback-context');
  details.append(node('summary', '', t('feedbackContext')), node('pre', '', context));
  return details;
}

export function feedbackPage(app, actions, back) {
  const draft = app.feedbackDraft;
  const kinds = node('div', 'proposal-actions');
  kinds.setAttribute('role', 'group');
  kinds.setAttribute('aria-label', t('feedbackKind'));
  for (const kind of ['bug', 'idea'])
    kinds.append(choice(t(kind === 'bug' ? 'feedbackBug' : 'feedbackIdea'), draft.kind === kind,
      () => actions.setFeedbackDraft({ kind })));
  const send = node('button', 'editor-save', t('feedbackSend'));
  send.type = 'button';
  send.disabled = draft.sending;
  send.addEventListener('click', actions.sendFeedback);
  return [back(), kinds, ...textArea('feedback-text', t('feedbackLabel'), draft, feedbackMax),
    honeypotField(), send, status(draft), contextNote(actions.feedbackContext()),
    node('p', 'menu-note', t('feedbackPublic'))];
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

export function flagPage(app, actions, back) {
  const draft = app.flagDraft;
  const rows = [back()];
  if (draft.card === null) {
    const cards = visibleCards(app.frame);
    rows.push(node('p', 'menu-note', t(cards.length ? 'flagPick' : 'flagNone')));
    for (const card of cards) {
      const item = node('button', 'menu-row flag-card', card);
      item.type = 'button';
      item.addEventListener('click', () => actions.setFlagDraft({ card, status: '', ticket: null }));
      rows.push(item);
    }
    if (draft.status) rows.push(status(draft));
    return rows;
  }
  const reasons = node('div', 'proposal-actions');
  reasons.setAttribute('role', 'group');
  reasons.setAttribute('aria-label', t('flagReason'));
  for (const reason of REASONS)
    reasons.append(choice(t(`flag_${reason}`), draft.reason === reason,
      () => actions.setFlagDraft({ reason })));
  const send = node('button', 'editor-save', t('flagSend'));
  send.type = 'button';
  send.disabled = draft.sending || draft.reason === null;
  send.addEventListener('click', actions.sendCardReport);
  const other = node('button', 'mini', t('flagOther'));
  other.type = 'button';
  other.addEventListener('click', () => actions.setFlagDraft({ card: null, reason: null, status: '', ticket: null }));
  rows.push(node('p', 'proposal-content', draft.card), other, node('p', 'eyebrow', t('flagReason')),
    reasons, ...textArea('flag-text', t('flagNote'), draft, 500), honeypotField(), send,
    status(draft), contextNote(actions.feedbackContext()), node('p', 'menu-note', t('flagPublic')));
  return rows;
}

// What the visitor typed is checked here as well as on the server.
export function feedbackLengthOk(text) {
  return characters(text) >= feedbackMin && characters(text) <= feedbackMax;
}
