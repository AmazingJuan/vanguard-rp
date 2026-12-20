// Needs a running backend and DATABASE_URL (to promote staff).
const test = require('node:test');
const assert = require('node:assert');
const { inventory, vehicles, call, player, staffPlayer, sql } = require('./support');
const { itemType, slotsUsed } = require('../dist/inventory/items');
const { WEAPONS, MAGAZINES } = require('../dist/inventory/weapons.rules');
const { CRATES, crateKey, crateOf, crateOrder } = require('../dist/inventory/crates.rules');

const skip = !process.env.DATABASE_URL;
const at = { position: { x: 1900, y: 900, z: 9 } };
const item = (who, method, key, extra = {}) => call(inventory, method, { ...who, item: key, ...extra });
const bag = async (who) => (await call(inventory, 'GetInventory', who)).items;
const sync = async (who, left = []) => (await call(inventory, 'SyncWeapons', { ...who, left })).weapons;
const open = (who, groundId) => call(inventory, 'OpenCrate', { ...who, groundId });
const move = (who, groundId, into, quantity = 1) => call(inventory, 'MoveCrate', { ...who, groundId, into, quantity });
const lying = async (id) => (await call(inventory, 'ListGround', {})).items.find((i) => i.id === id);

/// Someone of the staff, and a crate they made and left on the ground.
async function withCrate(order) {
  const me = await staffPlayer(2);
  const made = await item(me, 'CreateItem', order);
  assert.equal(made.status, 1, made.message);
  const key = (await bag(me)).find((i) => i.held).key;
  assert.equal((await item(me, 'DropItem', '', { at })).status, 1);
  const [{ id }] = await sql('SELECT id FROM ground_items WHERE item = $1', [key]);
  return { me, key, id };
}

test('there is a crate for every weapon and one for its magazines, and the key says which', () => {
  for (const kind of Object.keys(WEAPONS)) {
    for (const holds of ['gun', 'ammo']) {
      const type = `crate:${holds}:${kind}`;
      assert.ok(CRATES[type], type);
      assert.equal(crateOf(crateKey(type, 7)), CRATES[type]);
      assert.deepEqual([CRATES[type].kind, CRATES[type].holds], [kind, holds]);
      assert.ok(CRATES[type].name.length <= 20, 'the name fits its card');
    }
  }
  for (const key of ['crate:gun:m4', 'crate:gun:nope:CJ-000001', 'crate:gun:m4:full']) assert.equal(itemType(key), undefined);
  for (const key of ['crate:gun:nope:full', 'crate:gun:m4', 'm4']) assert.equal(crateOrder(key), undefined);
  assert.equal(slotsUsed(['soda', crateKey('crate:gun:m4', 1)]), 1, 'in the arms, not in the bag');
});

test('only the staff makes crates, they arrive in the arms and what is inside is on record', { skip }, async () => {
  const nobody = await player();
  assert.equal((await item(nobody, 'CreateItem', 'crate:gun:m4:full')).status, 11);
  const me = await staffPlayer(2);
  const made = await item(me, 'CreateItem', 'crate:gun:m4:full');
  assert.deepEqual([made.status, made.handModel, made.itemName], [1, 1271, 'Caja de M4']);
  assert.match((await item(me, 'CreateItem', 'crate:ammo:m4:empty')).message, /manos libres/);
  const [{ metadata }] = await sql("SELECT metadata FROM audit_logs WHERE event_type = 'ADMIN_CREATE_ITEM' AND actor_character_id = $1", [me.characterId]);
  assert.equal(metadata.weapons.length, 10);
  assert.equal(new Set(metadata.weapons).size, 10);
});

test('with a crate in the arms no weapon is drawn and it is not put away', { skip }, async () => {
  const me = await staffPlayer(2);
  for (const key of ['pistol', 'mag_pistol', 'crate:ammo:m4:empty']) assert.equal((await item(me, 'CreateItem', key)).status, 1);
  const [gun] = await sync(me);
  assert.match((await item(me, 'UseItem', gun.key)).message, /no cabe en la mochila/);
  const key = (await bag(me)).find((i) => i.held).key;
  assert.match((await item(me, 'UseItem', key)).message, /no cabe en la mochila/);
});

test('the last weapon in is the first one out, with its bullets and its number', { skip }, async () => {
  const { me, id } = await withCrate('crate:gun:pistol:empty');
  assert.deepEqual([(await open(me, id)).takeRefusal, (await open(me, id)).putRefusal], ['La caja está vacía', 'No llevas: Pistola 9 mm']);
  for (const key of ['pistol', 'mag_pistol', 'mag_pistol']) await item(me, 'CreateItem', key);
  const [gun] = await sync(me);
  await sync(me, [{ item: gun.key, rounds: 9, loads: gun.loads }]);
  const put = await move(me, id, true);
  assert.deepEqual([put.status, put.count, put.carried, put.takeRefusal], [1, 1, 0, '']);
  assert.match(put.message, /VG-\d{6}/);
  assert.deepEqual(await sync(me), []);
  assert.equal((await lying(id)).count, 1);
  await item(me, 'CreateItem', 'pistol');
  assert.match((await open(me, id)).takeRefusal, /arma corta/);
  assert.equal((await move(me, id, false)).status, 6);
  const [second] = await sync(me);
  await move(me, id, true);
  await move(me, id, false);
  assert.equal((await sync(me))[0].key, second.key);
  await item(me, 'DropItem', second.key, { at });
  await move(me, id, false);
  assert.deepEqual((await sync(me)).map((w) => [w.key, w.rounds]), [[gun.key, 9]]);
});

test('a crate takes only its own kind, and no more than fit', { skip }, async () => {
  const { me, id } = await withCrate('crate:gun:m4:full');
  assert.equal((await open(me, id)).count, 10);
  await item(me, 'CreateItem', 'ak47');
  assert.match((await move(me, id, true)).message, /No llevas: M4/);
  const other = await staffPlayer(2);
  await item(other, 'CreateItem', 'm4');
  assert.equal((await open(other, id)).putRefusal, 'La caja está llena');
  assert.equal((await move(other, id, true)).status, 6);
  assert.equal((await sync(other)).length, 1);
});

test('magazines move one, five or all at a time, as many as fit', { skip }, async () => {
  const { me, id } = await withCrate('crate:ammo:m4:full');
  const count = async () => (await bag(me)).find((i) => i.key === 'mag_m4')?.quantity ?? 0;
  let res = await move(me, id, false, 1);
  assert.deepEqual([res.status, res.count, res.carried], [1, 39, 1]);
  res = await move(me, id, false, 5);
  assert.deepEqual([res.count, res.carried, await count()], [35, 5, 5], 'only four more fitted');
  assert.equal(res.takeRefusal, 'No te cabe más');
  assert.equal((await move(me, id, false, 5)).status, 6);
  res = await move(me, id, true, 0);
  assert.deepEqual([res.count, res.carried, await count()], [40, 0, 0]);
  assert.equal(res.message, `Guardaste: ${MAGAZINES.mag_m4.name} x5`);
  await move(me, id, false, 2);
  await item(me, 'CreateItem', 'mag_m4');
  res = await move(me, id, true, 0);
  assert.deepEqual([res.count, res.carried], [40, 1], 'what does not fit stays with them');
});

test('carried away it keeps what is inside; nobody else can use it meanwhile', { skip }, async () => {
  const { me, key, id } = await withCrate('crate:ammo:ak47:full');
  const other = await player();
  assert.equal((await call(inventory, 'PickUp', { ...other, groundId: id })).handModel, 2358);
  assert.equal((await open(me, id)).status, 5);
  assert.equal((await move(me, id, false)).status, 5);
  const third = await player();
  assert.equal((await item(other, 'GiveItem', key, { targetCharacterId: third.characterId })).status, 1);
  assert.equal((await call(inventory, 'GetInventory', third)).handModel, 2358);
  const dropped = await item(third, 'DropItem', '', { at: { ...at, angle: 90 } });
  assert.deepEqual([dropped.status, dropped.handModel], [1, 0]);
  assert.equal((await item(third, 'DropItem', '', { at })).status, 6, 'nothing left in the hands');
  const [{ id: again }] = await sql('SELECT id FROM ground_items WHERE item = $1', [key]);
  const seen = await lying(again);
  assert.deepEqual([seen.count, seen.capacity, seen.at.angle], [40, 40, 90]);
});

test('two people at the same crate never get the same thing', { skip }, async () => {
  const { me, key, id } = await withCrate('crate:gun:mp5:empty');
  await item(me, 'CreateItem', 'mp5');
  await move(me, id, true);
  const people = await Promise.all([player(), player(), player(), player()]);
  const res = await Promise.all(people.map((p) => move(p, id, false)));
  assert.equal(res.filter((r) => r.status === 1).length, 1);
  assert.equal((await Promise.all(people.map((p) => sync(p)))).flat().length, 1);
  // Taking out while someone carries it away: either way nothing is doubled.
  await item(me, 'CreateItem', 'mp5');
  await move(me, id, true);
  const [a, b] = [await player(), await player()];
  await Promise.all([move(a, id, false), call(inventory, 'PickUp', { ...b, groundId: id })]);
  const inside = await sql('SELECT 1 FROM crate_weapons WHERE crate = $1', [key]);
  assert.equal(inside.length + (await sync(a)).length, 1);
});

test('it lasts a day with something inside, an hour empty, and using it starts again', { skip }, async () => {
  const { me, id } = await withCrate('crate:ammo:mp5:empty');
  const hours = async () => (await sql('SELECT round(extract(epoch FROM expires_at - NOW()) / 3600)::int AS h FROM ground_items WHERE id = $1', [id]))[0].h;
  assert.equal(await hours(), 1);
  await item(me, 'CreateItem', 'mag_mp5');
  await move(me, id, true);
  assert.equal(await hours(), 24);
  await sql("UPDATE ground_items SET expires_at = NOW() + INTERVAL '5 minutes' WHERE id = $1", [id]);
  await open(me, id);
  assert.equal(await hours(), 24);
  await move(me, id, false);
  assert.equal(await hours(), 1);
  await sql('UPDATE ground_items SET expires_at = NOW() WHERE id = $1', [id]);
  assert.equal((await open(me, id)).status, 5);
});

test('a crate does not fit in a trunk yet, and other things are not crates', { skip }, async () => {
  const me = await staffPlayer(2);
  await item(me, 'CreateItem', 'crate:gun:ak47:empty');
  const key = (await bag(me)).find((i) => i.held).key;
  const [{ id }] = await sql(
    `INSERT INTO vehicles (model_key, owner_character_id, x, y, z, angle, fuel)
     VALUES ('premier', $1, 900, 900, 9, 0, 20) RETURNING id`, [me.characterId]);
  await sql('UPDATE vehicles SET locked = false WHERE id = $1', [id]);
  const vehicle = { ...me, vehicleId: id, at: { x: 900, y: 900, z: 9 } };
  assert.match((await call(vehicles, 'MoveTrunk', { vehicle, item: key, intoTrunk: true })).message, /no cabe en el maletero/);
  const [{ id: soda }] = await sql("INSERT INTO ground_items (item, x, y, z, interior, virtual_world) VALUES ('soda', 1, 1, 1, 0, 0) RETURNING id");
  assert.equal((await open(me, soda)).status, 5);
});
