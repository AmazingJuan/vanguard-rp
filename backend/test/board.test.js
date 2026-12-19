// Rules need nothing; the rest needs a running backend and DATABASE_URL.
const test = require('node:test');
const assert = require('node:assert');
const { board, call, player, quiet, sql } = require('./support');
const { MAX_PROPOSALS, proposalsFor } = require('../dist/board/board.rules');
const { cityDay } = require('../dist/common/city-day');
const { eligibilityOf } = require('../dist/errands/errands');
const { errandsFor } = require('../dist/errands/errands.rules');

const skip = !process.env.DATABASE_URL;
const shop = { name: 'Súper de prueba', position: { x: 1, y: 2, z: 3 } };
const texts = (s) => proposalsFor(s).map((p) => p.text);

test('proposals say how far they are and about what they pay', () => {
  const list = proposalsFor({ shop, roomForCrates: true, open: new Set(), at: { x: 1630, y: -2325, z: 13.5 } });
  const depot = list.find((p) => p.place === 'Central de reparto');
  assert.ok(depot.metres < 15, 'standing at the depot');
  assert.ok(depot.pay > 40 && list.every((p) => p.pay > 0));
  assert.ok(list.every((p) => p.metres > 0), 'every one has a distance');
  assert.ok(proposalsFor({ shop, roomForCrates: true, open: new Set() }).every((p) => p.metres === 0), 'unknown position');
});

test('only what exists is offered, in a fixed order', () => {
  assert.deepEqual(texts({ shop, roomForCrates: true, open: new Set() }), [
    'Súper de prueba necesita comida', 'Reparte un paquete', 'Pesca en el muelle', 'Prepara cajas de comida',
  ]);
  assert.deepEqual(texts({ roomForCrates: false, open: new Set() }), ['Reparte un paquete', 'Pesca en el muelle']);
  assert.ok(proposalsFor({ shop, roomForCrates: true, open: new Set() }).length <= MAX_PROPOSALS);
  const [first] = proposalsFor({ shop, roomForCrates: true, open: new Set() });
  assert.deepEqual(first.position, shop.position, 'choosing it marks the shop');
});

test('what a pending errand asks for comes first, and says why', () => {
  const list = proposalsFor({ shop: { ...shop, units: 4 }, roomForCrates: true, open: new Set(['fish', 'packing']) });
  assert.deepEqual(list.map((p) => p.text), [
    'Pesca en el muelle', 'Prepara cajas de comida', 'Súper de prueba necesita comida', 'Reparte un paquete',
  ]);
  assert.deepEqual(list.map((p) => p.reason), ['de un encargo', 'de un encargo', 'quedan 4 raciones', '']);
  const rain = proposalsFor({ roomForCrates: false, open: new Set(), raining: true });
  assert.equal(rain.find((p) => p.place === 'Muelle de pesca').reason, 'con lluvia pican más');
});

test('the board shows level, missions with their progress and real proposals', { skip }, async () => {
  const me = await player();
  await sql('DELETE FROM errand_days WHERE character_id = $1', [me.characterId]);
  const empty = await call(board, 'Get', me);
  assert.equal(empty.status, 1);
  assert.equal(empty.level, 1);
  assert.equal(empty.xpToNext, 100);
  assert.equal(empty.errands.length, 3);
  // What is possible right now counts: without rain ahead, nobody is asked to fish in the rain.
  const can = await eligibilityOf({ query: (t, p) => sql(t, p).then((rows) => ({ rows })) }, me.characterId);
  assert.deepEqual(
    empty.errands.map((m) => m.title),
    errandsFor(me.characterId, cityDay(), 1, can).map((e) => e.title),
  );
  assert.ok(empty.errands.every((m) => m.percent === 0 && !m.paid));
  assert.ok(empty.proposals.length > 0 && empty.proposals.length <= MAX_PROPOSALS);

  await sql('UPDATE characters SET xp = 150 WHERE id = $1', [me.characterId]);
  const later = await call(board, 'Get', me);
  assert.equal(later.level, 2);
  assert.equal(later.xpToNext, 150);
});

test('a shop that needs food is offered, with where it is', { skip }, async () => {
  const me = await quiet(await player());
  const [door] = await sql(
    `INSERT INTO doors (name, out_x, out_y, out_z, out_angle, in_x, in_y, in_z, in_angle, in_interior, interior_name)
     VALUES ('Tablón de prueba', 2000, -2000, 13, 0, 0, 0, 0, 0, 17, 'Tienda 24/7') RETURNING id`,
  );
  try {
    await sql('INSERT INTO shop_stock (door_id, units) VALUES ($1, 0) ON CONFLICT (door_id) DO UPDATE SET units = 0', [door.id]);
    const needy = await call(board, 'Get', me);
    // Other tests keep shops of their own: some shop is first, and it has a place.
    assert.match(needy.proposals[0].text, /necesita comida$/);
    assert.equal(needy.proposals[0].place, needy.proposals[0].text.replace(/ necesita comida$/, ''));
    assert.ok(needy.proposals[0].position.x !== 0);
  } finally {
    await sql('DELETE FROM doors WHERE id = $1', [door.id]);
  }
});

test('the board is only for the owner of the character', { skip }, async () => {
  const me = await player();
  const other = await player();
  assert.equal((await call(board, 'Get', { ...other, characterId: me.characterId })).status, 5);
});
