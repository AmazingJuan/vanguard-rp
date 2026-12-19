const test = require('node:test');
const assert = require('node:assert');
const { admin, call, player, staffPlayer, sql } = require('./support');

const skip = !process.env.DATABASE_URL;

test('a catch is recorded and the staff online are told', { skip }, async () => {
  const [cheat, mod] = [await player(), await staffPlayer(1)];
  const report = { accountId: cheat.accountId, characterId: cheat.characterId, kind: 'armas', detail: 'arma 38' };
  const { staffAccountIds } = await call(admin, 'ReportCheat', report);
  assert.ok(staffAccountIds.includes(mod.accountId));
  assert.ok(!staffAccountIds.includes(cheat.accountId));
  const rows = await sql(
    "SELECT 1 FROM audit_logs WHERE event_type = 'ANTICHEAT' AND target_character_id = $1",
    [cheat.characterId],
  );
  assert.equal(rows.length, 1);
});
