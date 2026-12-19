// Needs a running backend and DATABASE_URL (to promote staff).
const test = require('node:test');
const assert = require('node:assert');
const { inventory, world, economy, characters, call, letters, player, staffPlayer } = require('./support');

const skip = !process.env.DATABASE_URL;

test('an outfit is paid once, worn, and free to put on again', { skip }, async () => {
  const [staff, me] = [await staffPlayer(2), await player()];
  const name = `Ropa ${letters()}`;
  await call(world, 'CreateDoor', {
    ...staff, name, interior: 'Tienda de ropa', outside: { position: { x: 1, y: 2, z: 3 } },
  });
  const doorId = (await call(world, 'ListDoors', {})).doors.find((d) => d.name === name).id;
  const wear = (item) => call(inventory, 'Buy', { ...me, doorId, item });
  const price = async (key) =>
    Number((await call(inventory, 'GetShop', { ...me, doorId })).forSale.find((i) => i.key === key).price);
  const skin = async () => (await call(characters, 'LoadCharacter', me)).character.skinId;

  assert.equal(await price('skin:26'), 0, 'the starting outfit is theirs');
  const results = await Promise.all([wear('skin:60'), wear('skin:60')]);
  assert.deepEqual(results.map((r) => [r.status, r.skin]), [[1, 60], [1, 60]]);
  assert.equal(Number((await call(economy, 'GetBalance', me)).cash), 400);
  assert.equal(await price('skin:60'), 0);
  assert.equal(await skin(), 60);
  assert.equal((await wear('skin:26')).status, 1);
  assert.equal(await skin(), 26);
  assert.equal((await wear('skin:999')).status, 5);
});
