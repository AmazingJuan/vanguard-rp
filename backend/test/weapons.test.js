// Needs a running backend and DATABASE_URL (to promote staff).
const test = require('node:test');
const assert = require('node:assert');
const { inventory, vehicles, call, player, staffPlayer, sql } = require('./support');
const { itemType, slotsUsed } = require('../dist/inventory/items');
const { WEAPONS, MAGAZINES, weaponKey, weaponOf } = require('../dist/inventory/weapons.rules');

const skip = !process.env.DATABASE_URL;
const at = { position: { x: 900, y: 900, z: 9 } };
const item = (who, method, key, extra = {}) => call(inventory, method, { ...who, item: key, ...extra });
const sync = async (who, left = []) => (await call(inventory, 'SyncWeapons', { ...who, left })).weapons;
const bag = async (who) => (await call(inventory, 'GetInventory', who)).items;
const left = (w, rounds) => ({ item: w.key, rounds, loads: w.loads });

/// Someone of the staff with a weapon of each of these kinds, and their magazines.
async function armed(...kinds) {
  const me = await staffPlayer(2);
  for (const kind of kinds) assert.equal((await item(me, 'CreateItem', kind)).status, 1);
  return me;
}

test('every weapon has its magazine and fits the bag; its key says what it is', () => {
  for (const [kind, w] of Object.entries(WEAPONS)) {
    assert.ok(itemType(w.magazine), kind);
    assert.equal(weaponOf(weaponKey(kind, 7)), w);
    assert.ok(w.name.length <= 20 && MAGAZINES[w.magazine].name.length <= 20, 'the name fits its card');
  }
  for (const key of ['weapon:pistol', 'weapon:nope:VG-000001', 'weapon:constructor:VG-000001', 'pistol']) assert.equal(itemType(key), undefined);
  assert.equal(slotsUsed([weaponKey('pistol', 1), weaponKey('m4', 2)]), 2);
});

test('only staff of some rank makes weapons, each with its own serial number and on record', { skip }, async () => {
  const [nobody, helper, a, b] = [await player(), await staffPlayer(1), await armed('pistol'), await armed('pistol')];
  for (const who of [nobody, helper]) {
    assert.equal((await item(who, 'CreateItem', 'pistol')).status, 11);
    assert.equal((await call(inventory, 'ListCreatable', who)).status, 11);
    assert.deepEqual(await bag(who), []);
  }
  assert.equal((await call(inventory, 'ListCreatable', a)).items.length, 12 + 24, 'weapons, magazines, and crates full and empty');
  const [[mine], [other]] = [await sync(a), await sync(b)];
  assert.notEqual(mine.key, other.key);
  assert.deepEqual([mine.gameId, mine.rounds, mine.magazine], [22, 0, 17]);
  const log = await sql("SELECT metadata FROM audit_logs WHERE event_type = 'ADMIN_CREATE_ITEM' AND actor_character_id = $1", [a.characterId]);
  assert.deepEqual(log.map((r) => r.metadata.item), [mine.key]);
  assert.equal((await item(a, 'CreateItem', 'constructor')).status, 5);
});

test('one short and one long at most, however they arrive', { skip }, async () => {
  const [a, b] = [await armed('pistol', 'm4'), await armed('deagle')];
  assert.match((await item(a, 'CreateItem', 'deagle')).message, /arma corta/);
  assert.match((await item(a, 'CreateItem', 'ak47')).message, /arma larga/);
  const [pistol, rifle] = (await sync(a)).sort((x, y) => x.gameId - y.gameId);
  assert.equal((await item(a, 'GiveItem', pistol.key, { targetCharacterId: b.characterId })).status, 6);
  assert.equal((await item(a, 'GiveItem', rifle.key, { targetCharacterId: b.characterId })).status, 1);
  assert.deepEqual([(await sync(a)).length, (await sync(b)).length], [1, 2]);
});

test('drawing empties the hand and loads an empty weapon; without magazines it says which one is missing', { skip }, async () => {
  const me = await armed('pistol');
  const [gun] = await sync(me);
  await sql("INSERT INTO inventory_items VALUES ($1, 'rod', 1)", [me.characterId]);
  await item(me, 'UseItem', 'rod');
  assert.match((await item(me, 'UseItem', gun.key)).message, /Cargador de pistola/);
  assert.ok((await bag(me)).find((i) => i.key === 'rod').held, 'a refusal changes nothing');
  await item(me, 'CreateItem', 'mag_pistol');
  const drawn = await item(me, 'UseItem', gun.key);
  assert.deepEqual([drawn.status, drawn.handModel, drawn.itemName], [1, 0, 'Pistola 9 mm']);
  assert.deepEqual((await bag(me)).filter((i) => i.held || i.key === 'mag_pistol'), []);
  assert.equal((await sync(me))[0].rounds, 17);
  assert.equal((await item(me, 'UseItem', gun.key)).status, 1, 'with bullets in, none is needed');
});

test('magazines stay in the bag until shot: an empty weapon takes one, and each one used leaves', { skip }, async () => {
  const me = await armed('pistol', 'mag_pistol', 'mag_pistol', 'mag_pistol', 'mag_ak47');
  const magazines = async () => (await bag(me)).find((i) => i.key === 'mag_pistol')?.quantity ?? 0;
  let [gun] = await sync(me);
  assert.deepEqual([gun.rounds, gun.loads, gun.spare], [17, 1, 2], 'only those of its own count');
  assert.match((await item(me, 'UseItem', 'mag_pistol')).message, /solo al disparar/);
  const next = { item: gun.key, rounds: 12, loads: 2 };
  [gun] = await sync(me, [next]);
  assert.deepEqual([gun.rounds, gun.loads, gun.spare, await magazines()], [12, 2, 1, 1]);
  [gun] = await sync(me, [next]);
  assert.deepEqual([gun.rounds, gun.loads, gun.spare], [12, 2, 1], 'told twice, taken once');
  [gun] = await sync(me, [{ ...next, rounds: 18, loads: 3 }]);
  assert.deepEqual([gun.rounds, gun.loads, gun.spare], [12, 2, 1], 'more than a magazine holds');
  [gun] = await sync(me, [{ ...next, rounds: 0, loads: 3 }]);
  assert.deepEqual([gun.rounds, gun.loads, gun.spare, await magazines()], [0, 3, 0, 0]);
  assert.match((await item(me, 'UseItem', gun.key)).message, /Cargador de pistola/);
});

test('a magazine that is no longer in the bag gives no bullets', { skip }, async () => {
  const me = await armed('pistol', 'mag_pistol');
  const [gun] = await sync(me);
  const [after] = await sync(me, [{ item: gun.key, rounds: 17, loads: gun.loads + 1 }]);
  assert.deepEqual([after.rounds, after.loads], [0, 2]);
});

test('bullets only go down, only in what one carries, and an old count is ignored', { skip }, async () => {
  const [me, other] = [await armed('pistol', 'mag_pistol', 'mag_pistol'), await player()];
  const [gun] = await sync(me);
  for (const rounds of [10, 500, -5]) assert.equal((await sync(me, [left(gun, rounds)]))[0].rounds, 10);
  await sync(other, [left(gun, 0)]);
  await sync(me, [{ item: gun.key, rounds: 15, loads: 2 }]);
  assert.equal((await sync(me, [left(gun, 3)]))[0].rounds, 15, 'counted before the last magazine');
});

test('a dropped weapon keeps its bullets and its number, and outlasts other things', { skip }, async () => {
  const [a, b] = [await armed('ak47', 'mag_ak47'), await player()];
  const [gun] = await sync(a);
  await sync(a, [left(gun, 12)]);
  assert.equal((await item(a, 'DropItem', gun.key, { at })).status, 1);
  assert.deepEqual(await sync(a), []);
  await sql("INSERT INTO inventory_items VALUES ($1, 'soda', 1)", [a.characterId]);
  await item(a, 'DropItem', 'soda', { at });
  const hours = await sql(
    `SELECT item, round(extract(epoch FROM max(expires_at) - NOW()) / 3600)::int AS h FROM ground_items
     WHERE item IN ($1, 'soda') GROUP BY item`, [gun.key]);
  assert.deepEqual(Object.fromEntries(hours.map((r) => [r.item, r.h])), { [gun.key]: 24, soda: 1 });
  const lying = (await call(inventory, 'ListGround', {})).items.find((i) => i.item === gun.key);
  assert.equal(lying.name, 'AK-47');
  assert.equal((await call(inventory, 'PickUp', { ...b, groundId: lying.id })).status, 1);
  assert.deepEqual((await sync(b)).map((w) => [w.key, w.rounds]), [[gun.key, 12]]);
});

test('what expired is gone, but its number can still be looked up', { skip }, async () => {
  const me = await armed('shotgun');
  const [gun] = await sync(me);
  await item(me, 'DropItem', gun.key, { at });
  const [{ id }] = await sql("UPDATE ground_items SET expires_at = NOW() WHERE item = $1 RETURNING id", [gun.key]);
  assert.equal((await call(inventory, 'PickUp', { ...me, groundId: id })).status, 5);
  assert.ok(!(await call(inventory, 'ListGround', {})).items.some((i) => i.id === id));
  assert.equal((await sql('SELECT 1 FROM weapons WHERE item = $1', [gun.key])).length, 1);
});

test('a weapon goes in the trunk and comes out with its bullets', { skip }, async () => {
  const me = await armed('mp5', 'mag_mp5');
  const [gun] = await sync(me);
  const [{ id }] = await sql(
    `INSERT INTO vehicles (model_key, owner_character_id, x, y, z, angle, fuel)
     VALUES ('premier', $1, 900, 900, 9, 0, 20) RETURNING id`, [me.characterId]);
  const vehicle = { ...me, vehicleId: id, at: { x: 900, y: 900, z: 9 } };
  await sql('UPDATE vehicles SET locked = false WHERE id = $1', [id]);
  const move = (intoTrunk) => call(vehicles, 'MoveTrunk', { vehicle, item: gun.key, intoTrunk });
  const put = await move(true);
  assert.equal(put.status, 1, put.message);
  assert.deepEqual(await sync(me), []);
  assert.equal((await move(false)).status, 1);
  assert.equal((await sync(me))[0].rounds, 30);
});
