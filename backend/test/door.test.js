// Needs a running backend and DATABASE_URL (to promote staff and audit the ledger).
const test = require('node:test');
const assert = require('node:assert');
const { world, economy, call, letters, player, staffPlayer, sql } = require('./support');

const A = { ENTER: 1, LOCK: 2, UNLOCK: 3, BUY: 4, SELL: 5, GIVE_KEY: 6, CHANGE_LOCKS: 7, SET_PRICE: 8, DELETE: 9 };
const skip = !process.env.DATABASE_URL;

const use = (who, doorId, action, extra = {}) => call(world, 'UseDoor', { ...who, doorId, action, ...extra });
const cash = async (who) => Number((await call(economy, 'GetBalance', who)).cash);

async function newDoor(staff, price) {
  const name = `Puerta ${letters()}`;
  const res = await call(world, 'CreateDoor', {
    ...staff, name, interior: 'Bar', outside: { position: { x: 10, y: 20, z: 3 } },
  });
  assert.equal(res.status, 1, res.message);
  const { doors } = await call(world, 'ListDoors', {});
  const { id } = doors.find((d) => d.name === name);
  if (price) assert.equal((await use(staff, id, A.SET_PRICE, { amount: price })).status, 1);
  return id;
}

test('only staff create doors, from the street, to a known interior', { skip }, async () => {
  const [staff, someone] = [await staffPlayer(2), await player()];
  const request = { name: 'Bar de prueba', interior: 'Bar', outside: { position: { x: 1, y: 1, z: 1 } } };
  assert.equal((await call(world, 'CreateDoor', { ...someone, ...request })).status, 11);
  assert.equal((await call(world, 'CreateDoor', { ...staff, ...request, interior: 'Luna' })).status, 5);
  assert.equal((await call(world, 'CreateDoor', { ...staff, ...request, name: '~r~x' })).status, 6);
  const indoors = { ...request, outside: { position: { x: 1, y: 1, z: 1 }, interior: 3 } };
  assert.equal((await call(world, 'CreateDoor', { ...staff, ...indoors })).status, 6);
});

test('buying charges once, even when the request is repeated or contested', { skip }, async () => {
  const staff = await staffPlayer(2);
  const [a, b] = [await player(), await player()];
  const id = await newDoor(staff, 400);

  const results = await Promise.all([
    use(a, id, A.BUY, { amount: 400 }), use(a, id, A.BUY, { amount: 400 }), use(b, id, A.BUY, { amount: 400 }),
  ]);
  const winners = [await cash(a), await cash(b)].sort();
  assert.deepEqual(winners, [100, 500], JSON.stringify(results));
  const [{ n }] = await sql(
    `SELECT COUNT(*)::int AS n FROM money_movements
     WHERE reason = 'property_purchase' AND from_character_id = ANY($1)`,
    [[a.characterId, b.characterId]],
  );
  assert.equal(n, 1);
});

test('a property dearer than the cash is paid partly from the bank', { skip }, async () => {
  const staff = await staffPlayer(2);
  const buyer = await player();
  const id = await newDoor(staff, 1500);
  assert.equal((await use(buyer, id, A.BUY, { amount: 999 })).status, 6, 'stale price');
  assert.equal((await use(buyer, id, A.BUY, { amount: 1500 })).status, 1);
  const balance = await call(economy, 'GetBalance', buyer);
  assert.deepEqual([Number(balance.cash), Number(balance.bankBalance)], [0, 1000]);
});

test('keys, locks, selling and deleting', { skip }, async () => {
  const staff = await staffPlayer(2);
  const [owner, friend] = [await player(), await player()];
  const id = await newDoor(staff, 200);
  await use(owner, id, A.BUY, { amount: 200 }); // bought doors start locked

  assert.equal((await use(friend, id, A.ENTER)).status, 11);
  assert.equal((await use(friend, id, A.SELL)).status, 11);
  assert.equal((await use(owner, id, A.GIVE_KEY, { targetCharacterId: friend.characterId })).status, 1);
  assert.equal((await use(friend, id, A.ENTER)).status, 1);
  await use(owner, id, A.CHANGE_LOCKS);
  assert.equal((await use(friend, id, A.ENTER)).status, 11);

  assert.equal((await use(owner, id, A.SELL)).status, 1);
  assert.equal(await cash(owner), 400); // 500 - 200 + half back

  await use(friend, id, A.BUY, { amount: 200 });
  await sql('UPDATE characters SET virtual_world = $2, interior = 11 WHERE id = $1', [friend.characterId, 1000 + id]);
  assert.equal((await use(staff, id, A.DELETE)).status, 1);
  assert.equal(await cash(friend), 500, 'the price is returned');
  const [row] = await sql('SELECT virtual_world, interior, pos_x FROM characters WHERE id = $1', [friend.characterId]);
  assert.deepEqual(row, { virtual_world: 0, interior: 0, pos_x: 10 });
  assert.equal((await use(friend, id, A.ENTER)).status, 5);
});
