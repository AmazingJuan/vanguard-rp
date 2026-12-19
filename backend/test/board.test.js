// Rules need nothing; the rest needs a running backend and DATABASE_URL.
const test = require('node:test');
const assert = require('node:assert');
const { board, call, player, quiet, sql } = require('./support');
const { MAX_PROPOSALS, proposalsFor } = require('../dist/board/board.rules');
const { cityDay } = require('../dist/common/city-day');
const { errandsFor } = require('../dist/errands/errands.rules');

const skip = !process.env.DATABASE_URL;
const shop = { name: 'Súper de prueba', position: { x: 1, y: 2, z: 3 } };
const texts = (s) => proposalsFor(s).map((p) => p.text);

test('only what exists is offered, in a fixed order', () => {
  assert.deepEqual(texts({ shop, roomForCrates: true, open: new Set() }), [
    'Súper de prueba necesita comida', 'Reparte un paquete', 'Pesca en el muelle', 'Prepara cajas de comida',
  ]);
  assert.deepEqual(texts({ roomForCrates: false, open: new Set() }), ['Reparte un paquete', 'Pesca en el muelle']);
  assert.ok(proposalsFor({ shop, roomForCrates: true, open: new Set() }).length <= MAX_PROPOSALS);
  const [first] = proposalsFor({ shop, roomForCrates: true, open: new Set() });
  assert.deepEqual(first.position, shop.position, 'choosing it marks the shop');
});

test('what a pending mission asks for comes first', () => {
  assert.deepEqual(texts({ shop, roomForCrates: true, open: new Set(['fish', 'packing']) }), [
    'Pesca en el muelle (misión)', 'Prepara cajas de comida (misión)', 'Súper de prueba necesita comida', 'Reparte un paquete',
  ]);
});

test('the board shows level, missions with their progress and real proposals', { skip }, async () => {
  const me = await player();
  await sql('DELETE FROM errand_days WHERE character_id = $1', [me.characterId]);
  const empty = await call(board, 'Get', me);
  assert.equal(empty.status, 1);
  assert.equal(empty.level, 1);
  assert.equal(empty.xpToNext, 100);
  assert.equal(empty.missions.length, 3);
  assert.deepEqual(
    empty.missions.map((m) => m.name),
    errandsFor(me.characterId, cityDay(), 1).map((e) => e.title),
  );
  assert.ok(empty.missions.every((m) => m.done === 0 && !m.paid && m.target === 100));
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
