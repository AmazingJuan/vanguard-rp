// Needs a running backend with SEED_TEST_USER=true, and DATABASE_URL.
const test = require('node:test');
const assert = require('node:assert');
const { auth, characters, board, call, sql } = require('./support');

const skip = !process.env.DATABASE_URL || process.env.SEED_TEST_USER !== 'true';

test('the test user comes in with an errand on its second step and a streak of two', { skip }, async (t) => {
  const login = await call(auth, 'Login', { username: 'Prueba', password: 'prueba123', serverId: 'test-seeder' });
  if (login.status === 4) return t.skip('Prueba está jugando ahora mismo');
  assert.equal(login.status, 1, login.message);
  const session = { accountId: login.accountId, sessionToken: login.sessionToken };
  try {
    const list = await call(characters, 'ListCharacters', session);
    const characterId = list.characters.find((c) => c.name === 'Carlos_Prueba').id;
    const today = await call(board, 'Get', { ...session, characterId });
    assert.equal(today.status, 1);
    assert.ok(today.errands.some((m) => m.percent > 0 && m.percent < 100 && !m.paid), 'one is under way');
    assert.equal((await sql('SELECT 1 FROM errand_claims WHERE character_id = $1', [characterId])).length, 0);
    const [streak] = await sql('SELECT days FROM errand_streaks WHERE character_id = $1', [characterId]);
    assert.ok(streak.days >= 2);
    const { goal } = today;
    assert.ok(goal.mine > 0 && goal.city > 0, 'the goal of the week has progress');
  } finally {
    await call(auth, 'Logout', session);
  }
});
