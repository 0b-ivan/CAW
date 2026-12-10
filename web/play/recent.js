// Cards this browser saw as host, so the next room of the same group starts with
// other prompts and answers. Only hashes of card texts, kept in localStorage.
// The server matches them in server/src/session/RecentCards.cpp.

const KEY = 'caw.recent';
const KEEP = 600;       // RecentCards::kMaxCards
const PER_MESSAGE = 80; // RecentCards::kMaxPerMessage

// FNV-1a over the UTF-8 text, the same as RecentCards::hash on the server.
export function cardHash(text) {
  let hash = 0x811c9dc5;
  for (const byte of new TextEncoder().encode(text)) hash = Math.imul(hash ^ byte, 0x01000193) >>> 0;
  return hash;
}

function load() {
  try {
    const saved = JSON.parse(localStorage.getItem(KEY) ?? '[]');
    return Array.isArray(saved) ? saved.filter(Number.isInteger) : [];
  } catch {
    return [];
  }
}

function save(hashes) {
  try {
    localStorage.setItem(KEY, JSON.stringify(hashes.slice(0, KEEP)));
  } catch {
    // Without storage the next room simply starts from the full deck.
  }
}

// Notes the prompt and, at the reveal, every played answer. Newest first, each once.
export function rememberCards(frame) {
  const texts = [];
  if (frame.prompt) texts.push(frame.prompt);
  if (frame.phase === 'reveal') for (const play of frame.plays ?? []) texts.push(...play.cards);
  if (!texts.length) return;
  const fresh = texts.map(cardHash);
  const hashes = load();
  if (fresh.every((hash) => hashes.includes(hash))) return;
  save([...new Set([...fresh, ...hashes])]);
}

// The saved hashes as "recent" messages, sent right before "start".
export function recentMessages() {
  const hashes = load();
  const messages = [];
  for (let i = 0; i < hashes.length; i += PER_MESSAGE)
    messages.push({ type: 'recent', cards: hashes.slice(i, i + PER_MESSAGE) });
  return messages;
}
