// Needs a running backend reading the repository's maps/, and DATABASE_URL (to promote staff).
const test = require('node:test');
const assert = require('node:assert');
const { auth, characters, scenery, call, player, staffPlayer } = require('./support');

const skip = !process.env.DATABASE_URL;

test('the game server gets the mapping of the map files', async () => {
  const world = await call(scenery, 'LoadScenery', {});
  assert.ok(world.objects.length && world.labels.length && world.pickups.length);
  const cone = world.objects.find((o) => o.streamDistance === 40);
  assert.equal(cone.interior, 0, 'the sample map has a short-range object to see it stream');
  assert.equal(cone.virtualWorld, 0);
});

test('only staff reload it, and nothing in the sample map is left out', { skip }, async () => {
  const someone = await call(scenery, 'ReloadScenery', await player());
  assert.equal(someone.status, 11);
  assert.equal(someone.scenery, null);

  const res = await call(scenery, 'ReloadScenery', await staffPlayer(2));
  assert.equal(res.status, 1, res.message);
  assert.deepEqual(res.warnings, []);
  assert.match(res.message, /objetos/);
  assert.ok(res.scenery.objects.length);
});

test('the test user can log in and reload', { skip: skip || process.env.SEED_TEST_USER !== 'true' }, async (t) => {
  const login = await call(auth, 'Login', { username: 'Prueba', password: 'prueba123', serverId: 'test-scenery' });
  if (login.status === 4) return t.skip('Prueba está jugando ahora mismo');
  assert.equal(login.status, 1, login.message);
  const session = { accountId: login.accountId, sessionToken: login.sessionToken };
  try {
    const list = await call(characters, 'ListCharacters', session);
    const characterId = list.characters.find((c) => c.name === 'Carlos_Prueba').id;
    assert.equal((await call(scenery, 'ReloadScenery', { ...session, characterId })).status, 1);
  } finally {
    await call(auth, 'Logout', session);
  }
});
