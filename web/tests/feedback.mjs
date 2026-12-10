// What a bug report may carry from a script error. Run with: node web/tests/feedback.mjs
import assert from 'node:assert/strict';

const { errorKind } = await import('../feedback.js');

// V8 quotes the JSON it failed on; a game frame holds player names.
assert.equal(errorKind('SyntaxError: Unexpected token \'x\', "{"players":[{"name":"Lea"}]..." is not valid JSON'),
  'SyntaxError: Unexpected token');
assert.equal(errorKind('TypeError: Cannot read properties of undefined (reading \'name\')'),
  'TypeError: Cannot read properties of undefined (reading');
assert.equal(errorKind('Error: „Lea“ fehlt'), 'Error:');
assert.equal(errorKind('Script error.'), 'Script error.');
assert.equal(errorKind('"Lea"'), 'error');
assert.equal(errorKind(undefined), 'undefined');
console.log('PASS feedback: script errors lose everything from the first quote on');
