// The card hash must match RecentCards::hash on the server (test_session.cpp has the
// same values), and the list must fit the server's limits. Run with: node web/tests/recent.mjs
import assert from 'node:assert/strict';

const store = new Map();
globalThis.localStorage = {
  getItem: (key) => (store.has(key) ? store.get(key) : null),
  setItem: (key, value) => store.set(key, String(value)),
};
const { cardHash, recentMessages, rememberCards } = await import('../play/recent.js');

assert.equal(cardHash(''), 2166136261);
assert.equal(cardHash('Testantwort 1'), 2010993093);
assert.equal(cardHash('Ein YAML-Arschgeweih'), 313995949);
assert.equal(cardHash('Wärme für ___.'), 3896801399);

// Newest first, each card once, prompts always, answers only at the reveal.
rememberCards({ phase: 'playing', prompt: 'Frage 1 ___.', plays: [] });
rememberCards({ phase: 'judging', prompt: 'Frage 1 ___.', plays: [{ cards: ['Geheim'] }] });
rememberCards({ phase: 'reveal', prompt: 'Frage 1 ___.', plays: [{ cards: ['A'] }, { cards: ['B', 'C'] }] });
const saved = JSON.parse(store.get('caw.recent'));
assert.deepEqual(saved, ['Frage 1 ___.', 'A', 'B', 'C'].map(cardHash));
assert.ok(!saved.includes(cardHash('Geheim')));

// At most 600 kept, sent as messages of at most 80 hashes that stay below 1024 bytes.
for (let i = 0; i < 700; ++i) rememberCards({ phase: 'playing', prompt: `Frage ${i} ___.`, plays: [] });
assert.equal(JSON.parse(store.get('caw.recent')).length, 600);
assert.equal(JSON.parse(store.get('caw.recent'))[0], cardHash('Frage 699 ___.'));
const messages = recentMessages();
assert.equal(messages.length, 8);
for (const message of messages) {
  assert.equal(message.type, 'recent');
  assert.ok(message.cards.length <= 80);
  assert.ok(JSON.stringify(message).length < 1024);
}
console.log('PASS: card hashes match the server, recent list fits its limits');
