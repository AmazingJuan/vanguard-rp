const test = require('node:test');
const assert = require('node:assert');
const fs = require('fs');
const path = require('path');
const { execFileSync } = require('child_process');

const fixture = path.join(__dirname, '../../game-server/tests/fixtures/real_texts.hpp');

test('the texts the game tests measure are the real ones', () => {
  assert.doesNotThrow(
    () => execFileSync('node', [path.join(__dirname, '../scripts/dump-texts.js'), '--check', fixture]),
    'run: node backend/scripts/dump-texts.js',
  );
  assert.ok(fs.statSync(fixture).size > 1000);
});
