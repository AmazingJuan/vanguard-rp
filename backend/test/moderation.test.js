const test = require('node:test');
const assert = require('node:assert');
const { moderation, auth, call, player, staffPlayer, sql, newAccount } = require('./support');

const skip = !process.env.DATABASE_URL;
const ask = (who, method, more = {}) => call(moderation, method, { ...who, ...more });
const nameOf = async (who) =>
  (await sql('SELECT username FROM accounts WHERE id = $1', [who.accountId]))[0].username;

test('a report reaches the staff once and is closed by them', { skip }, async () => {
  const [me, other, mod] = [await player(), await player(), await staffPlayer(1)];
  const report = { targetCharacterId: other.characterId, reason: 'me persigue' };
  assert.equal((await ask(me, 'Report', { ...report, reason: ' ' })).status, 6);
  const sent = await ask(me, 'Report', report);
  assert.equal(sent.status, 1);
  assert.ok(sent.staffAccountIds.includes(mod.accountId));
  assert.equal((await ask(me, 'Report', report)).status, 3);
  assert.equal((await ask(other, 'OpenReports')).status, 11, 'players cannot read the queue');
  const mine = (await ask(mod, 'OpenReports')).reports.find((r) => r.targetCharacterId === other.characterId);
  if (mine) assert.equal((await ask(mod, 'CloseReport', { number: mine.id })).status, 1);
});

test('sanctions respect rank, leave history and can be lifted', { skip }, async () => {
  const [boss, mod, victim] = [await staffPlayer(3), await staffPlayer(2), await player()];
  const name = await nameOf(victim);
  assert.equal((await ask(victim, 'Ban', { name, reason: 'trampas', number: 1 })).status, 11);
  assert.equal((await ask(mod, 'Ban', { name: await nameOf(boss), reason: 'trampas', number: 1 })).status, 11);
  assert.equal((await ask(mod, 'Ban', { name, reason: 'trampas', number: 2 })).status, 1);
  const login = () => call(auth, 'Login', { username: name, password: 'secreta123', serverId: 'test-1' });
  assert.equal((await login()).status, 12);
  const { lines } = await ask(mod, 'History', { name });
  assert.ok(lines.some((l) => l.includes('BAN') && l.includes('trampas')));
  assert.equal((await ask(mod, 'Unban', { name })).status, 1);
  assert.equal((await login()).status, 1);
});

test('only the top rank hands out ranks', { skip }, async () => {
  const [boss, mod] = [await staffPlayer(3), await staffPlayer(2)];
  const { username } = await newAccount();
  assert.equal((await ask(mod, 'SetStaffLevel', { name: username, number: 1 })).status, 11);
  assert.equal((await ask(boss, 'SetStaffLevel', { name: username, number: 1 })).status, 1);
});

test('the staff hears when someone watched comes in', { skip }, async () => {
  const [mod, suspect] = [await staffPlayer(1), await player()];
  const name = await nameOf(suspect);
  assert.equal((await ask(suspect, 'Arrived')).notice, '');
  assert.equal((await ask(mod, 'Watch', { name, reason: 'sospecha de trampas' })).status, 1);
  assert.match((await ask(suspect, 'Arrived')).notice, /sospecha/);
  assert.ok((await ask(mod, 'Watchlist')).lines.some((l) => l.startsWith(name)));
  assert.equal((await ask(mod, 'Unwatch', { name })).status, 1);
});
