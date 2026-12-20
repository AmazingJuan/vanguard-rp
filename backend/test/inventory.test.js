// Needs a running backend and DATABASE_URL (to promote staff).
const test = require('node:test');
const assert = require('node:assert');
const { randomUUID } = require('node:crypto');
const { Client } = require('pg');
const { inventory, world, economy, call, letters, player, staffPlayer, sql } = require('./support');
const { ITEMS, slotsUsed } = require('../dist/inventory/items');
const pockets = require('../dist/inventory/pockets');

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

const bag = (who) => call(inventory, 'GetInventory', who);
const put = (who, key, quantity = 1) => sql('INSERT INTO inventory_items VALUES ($1, $2, $3)', [who.characterId, key, quantity]);

test('what is not for consuming goes to the hand and back with the same click', { skip }, async () => {
  const me = await player();
  await put(me, 'rod');
  await put(me, 'fish', 2);
  const out = await item(me, 'UseItem', 'rod');
  assert.deepEqual([out.status, out.heal, out.handModel], [1, 0, ITEMS.rod.model]);
  assert.deepEqual((await bag(me)).items.filter((i) => i.held).map((i) => i.key), ['rod']);
  assert.equal((await item(me, 'UseItem', 'fish')).handModel, ITEMS.fish.model, 'one thing in the hand at a time');
  assert.equal((await bag(me)).handModel, ITEMS.fish.model);
  assert.equal((await item(me, 'UseItem', 'fish')).handModel, 0);
  assert.deepEqual(await carried(me), { rod: 1, fish: 2 }, 'nothing is spent');
  assert.equal((await item(me, 'UseItem', 'big_fish')).status, 5, 'only what one carries');
});

test('the hand empties when the last one leaves the bag, and not before', { skip }, async () => {
  const [me, other] = [await player(), await player()];
  await put(me, 'fish', 2);
  await item(me, 'UseItem', 'fish');
  const at = { position: { x: 1, y: 1, z: 1 } };
  assert.equal((await item(me, 'DropItem', 'fish', { at })).handModel, ITEMS.fish.model);
  assert.equal((await item(me, 'GiveItem', 'fish', { targetCharacterId: other.characterId })).handModel, 0);
  assert.equal((await bag(other)).handModel, 0, 'it arrives in the bag');
});

test('ten different things fill the bag, and all the fish is one of them', { skip }, async () => {
  const me = await player();
  assert.equal(slotsUsed(['fish', 'big_fish', 'fish_dorado_l', 'soda', 'gone']), 2);
  const doorId = await newShop();
  const kinds = Object.keys(ITEMS).filter((k) => !k.startsWith('fish') && k !== 'big_fish' && !k.startsWith('mag_'));
  for (const key of kinds.filter((k) => k !== 'soda')) await put(me, key);
  await put(me, 'fish');
  await put(me, 'fish_dorado_l');
  const { slotsUsed: used, slots } = await bag(me);
  assert.deepEqual([used, slots], [kinds.length, 10]);
  assert.equal((await trade(me, 'Buy', doorId, 'soda')).status, 1);
});

test('a full bag takes more of the same but no other kind; big things need the hands', { skip }, async () => {
  const me = await player();
  // Made-up things, known only to this process: the real catalogue does not fill a bag yet.
  for (let i = 0; i < 10; i += 1) ITEMS[`thing_${i}`] = { name: `Cosa ${i}`, max: 5, model: 1 };
  ITEMS.crate = { name: 'Caja', max: 1, model: 1271, size: 5 };
  const db = new Client({ connectionString: process.env.DATABASE_URL });
  await db.connect();
  const id = me.characterId;
  try {
    for (let i = 0; i < 9; i += 1) await pockets.add(db, id, `thing_${i}`);
    await pockets.toggleHand(db, id, 'thing_0');
    await assert.rejects(pockets.add(db, id, 'crate'), /manos libres/);
    await pockets.toggleHand(db, id, 'thing_0');
    await pockets.add(db, id, 'crate');
    assert.equal(await pockets.heldBy(db, id), 'crate');
    await assert.rejects(pockets.toggleHand(db, id, 'crate'), /no cabe en la mochila/);
    await assert.rejects(pockets.toggleHand(db, id, 'thing_1'), /no cabe en la mochila/);
    await pockets.add(db, id, 'thing_9'); // what is in the arms takes no slot
    await assert.rejects(pockets.add(db, id, 'soda'), /llena/);
    await pockets.add(db, id, 'thing_1');
    await pockets.remove(db, id, 'crate');
    assert.equal(await pockets.heldBy(db, id), undefined);
    await assert.rejects(pockets.add(db, id, 'soda'), /llena/);
  } finally {
    await db.end();
  }
});

test('a medkit or a vest is not spent on someone who does not need it', { skip }, async () => {
  const me = await player();
  for (const key of ['medkit', 'vest', 'soda']) await put(me, key);
  assert.equal((await item(me, 'UseItem', 'medkit', { health: 100 })).status, 6);
  assert.equal((await item(me, 'UseItem', 'vest', { health: 40, armor: 100 })).status, 6);
  assert.deepEqual(await carried(me), { medkit: 1, vest: 1, soda: 1 });
  assert.equal((await item(me, 'UseItem', 'soda', { health: 100 })).status, 1, 'a drink is also for the pleasure of it');
  assert.equal((await item(me, 'UseItem', 'medkit', { health: 99 })).heal, 100);
  assert.equal((await item(me, 'UseItem', 'vest', { health: 100 })).armor, 100);
});
