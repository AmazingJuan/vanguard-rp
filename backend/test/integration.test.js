// Needs a running backend: see "Tests" in the README.
// Needs a running backend: see "Tests" in the README.
const test = require('node:test');
const assert = require('node:assert');
const { grpc, auth, admin, characters, call, letters, newAccount, newCharacter } = require('./support');

test('rejects calls without the shared secret', async () => {
  await assert.rejects(call(auth, 'Ping', {}, 'wrong'), { code: grpc.status.UNAUTHENTICATED });
  await assert.rejects(call(characters, 'ListCharacters', {}, ''), {
    code: grpc.status.UNAUTHENTICATED,
  });
});

test('saves zero armor, interior and world', async () => {
  const { session } = await newAccount();
  const characterId = await newCharacter(session);
  const save = (state) => call(characters, 'SaveCharacterState', { ...session, characterId, ...state });

  await save({ health: 50, armor: 40, transform: { position: { x: 1, y: 2, z: 3 }, interior: 5, virtualWorld: 9, angle: 90 } });
  // Zero-valued fields are left off the wire, as the C++ client does.
  assert.equal((await save({ health: 80, transform: { position: { x: 4, y: 5, z: 6 } } })).status, 1);

  const { character } = await call(characters, 'LoadCharacter', { ...session, characterId });
  assert.equal(character.health, 80);
  assert.equal(character.armor, 0);
  assert.equal(character.transform.interior, 0);
  assert.equal(character.transform.virtualWorld, 0);
  assert.equal(character.transform.angle, 0);
  assert.equal(character.transform.position.x, 4);
});

test('requires a live session and ownership of the character', async () => {
  const owner = await newAccount();
  const other = await newAccount();
  const characterId = await newCharacter(owner.session);

  const forged = { accountId: owner.session.accountId, sessionToken: other.session.sessionToken };
  assert.equal((await call(characters, 'ListCharacters', forged)).status, 8);
  assert.equal((await call(characters, 'LoadCharacter', { ...other.session, characterId })).status, 5);
  const save = await call(characters, 'SaveCharacterState', { ...other.session, characterId, health: 1 });
  assert.equal(save.status, 5);
});

test('one session per account, renewed by heartbeat and released by logout', async () => {
  const { username, session } = await newAccount();
  const login = () => call(auth, 'Login', { username, password: 'secreta123', serverId: 'test-1' });

  assert.equal((await login()).status, 4);
  assert.deepEqual((await call(auth, 'Heartbeat', { sessions: [session] })).lostAccountIds, []);

  await call(auth, 'Logout', { ...session, sessionToken: 'not-mine' });
  assert.equal((await login()).status, 4);

  await call(auth, 'Logout', session);
  assert.deepEqual((await call(auth, 'Heartbeat', { sessions: [session] })).lostAccountIds, [session.accountId]);
  assert.equal((await login()).status, 1);
});

test('a restarting game server releases only its own sessions', async () => {
  const mine = await newAccount(`srv-${letters()}`);
  const serverId = `srv-${letters()}`;
  const theirs = await newAccount(serverId);

  assert.equal((await call(auth, 'ResetSessions', { serverId })).released, 1);
  assert.equal((await call(characters, 'ListCharacters', theirs.session)).status, 8);
  assert.equal((await call(characters, 'ListCharacters', mine.session)).status, 1);
});

test('AccountExists ignores letter case', async () => {
  const { username } = await newAccount();
  assert.equal((await call(auth, 'AccountExists', { username: username.toUpperCase() })).exists, true);
  assert.equal((await call(auth, 'AccountExists', { username: `u_${letters()}` })).exists, false);
});

test('register rejects short passwords and invalid usernames', async () => {
  const register = (username, password) =>
    call(auth, 'Register', { username, password, serverId: 'test-1' });
  assert.equal((await register(`u_${letters()}`, '123')).status, 6);
  assert.equal((await register('no spaces', 'secreta123')).status, 6);
});

test('a dead character wakes up at the hospital', async () => {
  const { session } = await newAccount();
  const characterId = await newCharacter(session);
  await call(characters, 'SaveCharacterState', {
    ...session, characterId, dead: true, armor: 50,
    transform: { position: { x: 1, y: 2, z: 3 }, interior: 5 },
  });

  const { character } = await call(characters, 'LoadCharacter', { ...session, characterId });
  assert.equal(character.health, 100);
  assert.equal(character.armor, 0);
  assert.equal(character.transform.interior, 0);
  assert.equal(character.transform.position.x, character.respawn.position.x);
});

test('the backend enforces the character limit, even with parallel requests', async () => {
  const { session } = await newAccount();
  const create = () => {
    const name = letters();
    return call(characters, 'CreateCharacter', {
      ...session, name: `${name[0].toUpperCase()}${name.slice(1)}_Limite`,
    });
  };

  const statuses = (await Promise.all([1, 2, 3, 4, 5].map(create))).map((r) => r.status).sort();
  assert.deepEqual(statuses, [1, 1, 1, 9, 9]);
  assert.equal((await call(characters, 'ListCharacters', session)).canCreate, false);
});

test('too many wrong passwords lock the account for a while', async () => {
  const { username, session } = await newAccount();
  await call(auth, 'Logout', session);
  const login = (password) => call(auth, 'Login', { username, password, serverId: 'test-1' });

  for (let i = 0; i < 5; i += 1) assert.equal((await login('incorrecta')).status, 2);
  assert.equal((await login('secreta123')).status, 10);
});

test('the same nick cannot be registered twice with other letter case', async () => {
  const { username } = await newAccount();
  const res = await call(auth, 'Register', {
    username: username.toUpperCase(), password: 'secreta123', serverId: 'test-1',
  });
  assert.equal(res.status, 3);
});

test('a player without rank cannot use staff actions', async () => {
  const actor = await newAccount();
  const target = await newAccount();
  const res = await call(admin, 'Authorize', {
    ...actor.session,
    characterId: await newCharacter(actor.session),
    action: 'ACTION_KICK',
    targetCharacterId: await newCharacter(target.session),
    reason: 'prueba',
  });
  assert.equal(res.status, 11);
});
