// Needs a running backend and DATABASE_URL (to promote staff).
const test = require('node:test');
const assert = require('node:assert');
const { randomUUID } = require('node:crypto');
const { inventory, world, economy, call, letters, player, staffPlayer } = require('./support');

const skip = !process.env.DATABASE_URL;
const cash = async (who) => Number((await call(economy, 'GetBalance', who)).cash);
const carried = async (who) => {
  const { items } = await call(inventory, 'GetInventory', who);
  return Object.fromEntries(items.map((i) => [i.key, i.quantity]));
};

async function newShop(interior = 'Tienda 24/7') {
  const staff = await staffPlayer(2);
  const name = `Tienda ${letters()}`;
  await call(world, 'CreateDoor', { ...staff, name, interior, outside: { position: { x: 1, y: 2, z: 3 } } });
  const door = (await call(world, 'ListDoors', {})).doors.find((d) => d.name === name);
  assert.equal(door.shop, interior !== 'Casa de CJ');
  return door.id;
}

const trade = (who, method, doorId, item) => call(inventory, method, { ...who, doorId, item });
const item = (who, method, key, extra = {}) => call(inventory, method, { ...who, item: key, ...extra });

test('buying charges and fills the pockets only up to the limit', { skip }, async () => {
  const [doorId, buyer] = [await newShop(), await player()];
  const results = await Promise.all(Array.from({ length: 5 }, () => trade(buyer, 'Buy', doorId, 'medkit')));
  assert.equal(results.filter((r) => r.status === 1).length, 3);
  assert.deepEqual(await carried(buyer), { medkit: 3 });
  assert.equal(await cash(buyer), 500 - 3 * 60, 'the refused ones cost nothing');
});

test('a door that is not a shop sells nothing, and shops only trade their own goods', { skip }, async () => {
  const [house, shop, someone] = [await newShop('Casa de CJ'), await newShop(), await player()];
  assert.equal((await trade(someone, 'Buy', house, 'soda')).status, 5);
  assert.equal((await trade(someone, 'Buy', shop, 'vest')).status, 5);
  assert.equal((await trade(someone, 'Sell', shop, 'fish')).status, 5, 'nothing to sell');
  assert.equal(await cash(someone), 500);
});

test('something used once cannot be used twice', { skip }, async () => {
  const [doorId, me] = [await newShop(), await player()];
  await trade(me, 'Buy', doorId, 'sandwich');
  const results = await Promise.all([item(me, 'UseItem', 'sandwich'), item(me, 'UseItem', 'sandwich')]);
  assert.deepEqual(results.map((r) => r.status).sort(), [1, 5]);
  assert.equal(results.find((r) => r.status === 1).heal, 25);
  assert.equal((await item(me, 'UseItem', 'nothing')).status, 5);
});

test('giving moves the thing, and only when the other can hold it', { skip }, async () => {
  const [doorId, a, b] = [await newShop(), await player(), await player()];
  await trade(a, 'Buy', doorId, 'rod');
  assert.equal((await item(a, 'GiveItem', 'rod', { targetCharacterId: b.characterId })).status, 1);
  assert.deepEqual([await carried(a), await carried(b)], [{}, { rod: 1 }]);
  await trade(a, 'Buy', doorId, 'rod');
  assert.equal((await item(a, 'GiveItem', 'rod', { targetCharacterId: b.characterId })).status, 6);
  assert.deepEqual(await carried(a), { rod: 1 }, 'kept when the other is full');
});

test('a dropped thing is picked up by exactly one person', { skip }, async () => {
  const [doorId, a, b, c] = [await newShop(), await player(), await player(), await player()];
  await trade(a, 'Buy', doorId, 'soda');
  const before = (await call(inventory, 'ListGround', {})).items.map((i) => i.id);
  await item(a, 'DropItem', 'soda', { at: { position: { x: 5, y: 6, z: 7 } } });
  const dropped = (await call(inventory, 'ListGround', {})).items.find((i) => !before.includes(i.id));
  const results = await Promise.all([b, c].map((p) => call(inventory, 'PickUp', { ...p, groundId: dropped.id })));
  assert.deepEqual(results.map((r) => r.status).sort(), [1, 5]);
  assert.equal(((await carried(b)).soda ?? 0) + ((await carried(c)).soda ?? 0), 1);
});

test('dying costs the medical fee once per death and never more than one has', { skip }, async () => {
  const me = await player();
  const die = (key = randomUUID()) => call(economy, 'ChargeDeath', { ...me, idempotencyKey: key });
  const key = randomUUID();
  const twice = await Promise.all([die(key), die(key)]);
  assert.deepEqual(twice.map((r) => Number(r.charged)).sort(), [0, 100]);
  assert.equal(await cash(me), 400);
  for (let i = 0; i < 24; i += 1) await die(); // 400 in cash and 2000 in the bank
  const broke = await die();
  assert.deepEqual([broke.status, Number(broke.charged), Number(broke.cash)], [1, 0, 0]);
});
