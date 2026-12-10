// Sending feedback, shared by the feedback page and the game. Only what the visitor typed
// and what the page shows them beforehand leaves the browser: never a session code or name.

// The server counts characters the same way and rejects anything outside these limits.
export const feedbackMin = 10;
export const feedbackMax = 4000;
export const characters = (text) => [...text.trim()].length;

const MAX_ERRORS = 5;
const recentErrors = [];

// Keeps the last few script errors of this page for a bug report. `scrub` removes what
// must not leave the browser, such as the session code.
export function watchErrors(scrub = (text) => text) {
  const remember = (text) => {
    recentErrors.push(scrub(String(text)).replace(/\s+/g, ' ').slice(0, 200));
    if (recentErrors.length > MAX_ERRORS) recentErrors.shift();
  };
  addEventListener('error', (event) => {
    const where = event.filename ? ` (${event.filename.replace(location.origin, '')}:${event.lineno})` : '';
    remember(`${event.message}${where}`);
  });
  addEventListener('unhandledrejection', (event) => remember(`unhandled: ${event.reason?.message ?? event.reason}`));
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

// The HTTP status: 201 sent, 400 invalid, 429 too many, 503 not stored; 0 for no answer.
export async function postFeedback(body) {
  try {
    const response = await fetch('/api/feedback', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ browser: navigator.userAgent.slice(0, 512), ...body }),
    });
    return response.status;
  } catch {
    return 0;
  }
}
