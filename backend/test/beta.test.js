const test = require('node:test');
const assert = require('node:assert');
const { moderation, call, player, staffPlayer, sql } = require('./support');

const skip = !process.env.DATABASE_URL;

test('bugs are noted for the staff and every entry is counted', { skip }, async () => {
  const [me, mod] = [await player(), await staffPlayer(1)];
  const reason = `la puerta no abre ${me.characterId.slice(0, 8)}`;
  assert.equal((await call(moderation, 'Bug', { ...me, reason })).status, 1);
  assert.equal((await call(moderation, 'Bugs', me)).status, 11);
  assert.ok((await call(moderation, 'Bugs', mod)).lines.some((l) => l.includes(reason)));
  assert.equal((await sql('SELECT 1 FROM logins WHERE account_id = $1', [me.accountId])).length, 1);
});
