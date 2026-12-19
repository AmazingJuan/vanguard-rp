// Rules need nothing; the rest needs a running backend and DATABASE_URL.
const test = require('node:test');
const assert = require('node:assert');
const { inventory, economy, call, player, sql } = require('./support');
const {
  ALL_DONE_BONUS, BONUS_CLAIM, MISSIONS, MISSIONS_PER_DAY, cityDay, missionsFor,
} = require('../dist/missions/missions.rules');

const skip = !process.env.DATABASE_URL;
const ID = '3f2c1a9e-8a55-4c1e-9a43-5f0f5d1a7b11';

test('the catalogue is made of different things with fair pay', () => {
  assert.equal(new Set(MISSIONS.map((m) => m.kind)).size, MISSIONS.length);
  for (const m of MISSIONS) assert.ok(m.reward >= 60 && m.reward <= 150, m.id);
  assert.ok(ALL_DONE_BONUS > 0);
});

test('each day brings three different missions, the same all day', () => {
  const today = missionsFor(ID, '2026-03-01');
  assert.equal(today.length, MISSIONS_PER_DAY);
  assert.equal(new Set(today.map((m) => m.id)).size, MISSIONS_PER_DAY);
  assert.deepEqual(missionsFor(ID, '2026-03-01'), today, 'coming back changes nothing');
  const seen = new Set();
  for (let d = 1; d <= 28; d++) seen.add(missionsFor(ID, `2026-02-${String(d).padStart(2, '0')}`).map((m) => m.id).join());
  assert.ok(seen.size > 5, 'days differ');
});

test('the day changes at midnight in the city', () => {
  // Bogota is five hours behind UTC all year.
  assert.equal(cityDay(new Date('2026-03-01T04:59:00Z'), 'America/Bogota'), '2026-02-28');
  assert.equal(cityDay(new Date('2026-03-01T05:00:00Z'), 'America/Bogota'), '2026-03-01');
  assert.equal(cityDay(new Date('2026-03-01T04:59:00Z'), 'UTC'), '2026-03-01');
});

/// A new character who has `wanted` among today's missions, and the others.
async function playerWith(wanted) {
  for (let i = 0; i < 60; i++) {
    const me = await player();
    const today = missionsFor(me.characterId, cityDay());
    if (wanted.every((id) => today.some((m) => m.id === id))) return { me, today };
  }
  throw new Error(`nobody got ${wanted}`);
}

async function shop() {
  const [door] = await sql(
    `INSERT INTO doors (name, out_x, out_y, out_z, out_angle, in_x, in_y, in_z, in_angle, in_interior, interior_name)
     VALUES ('Prueba de misiones', 2000, -2000, 13, 0, 0, 0, 0, 0, 17, 'Tienda 24/7') RETURNING id`,
  );
  await sql('INSERT INTO shop_stock (door_id, units) VALUES ($1, 30) ON CONFLICT (door_id) DO UPDATE SET units = 30', [door.id]);
  return door.id;
}

const cash = async (who) => Number((await call(economy, 'GetBalance', who)).cash);
const claims = (who) => sql('SELECT mission, paid FROM mission_claims WHERE character_id = $1 ORDER BY mission', [who.characterId]);
const movements = (who) =>
  sql("SELECT amount FROM money_movements WHERE to_character_id = $1 AND reason LIKE 'mission%'", [who.characterId]);

test('a mission pays when completed and never again that day', { skip }, async () => {
  const { me } = await playerWith(['meal']);
  const door = await shop();
  try {
    const buy = () => call(inventory, 'Buy', { ...me, doorId: door, item: 'sandwich' });
    const first = await buy();
    assert.equal(first.status, 1);
    assert.equal(Number(first.cash), 500 - 8 + 60, 'the cash shown includes the pay');
    assert.equal(first.progress.notes.length, 1);
    assert.equal(first.progress.notes[0].text, 'Compra algo de comer');
    assert.equal(Number(first.progress.notes[0].money), 60);
    const second = await buy();
    assert.deepEqual(second.progress.notes, []);
    assert.equal(Number(second.cash), 500 - 16 + 60);
    assert.deepEqual((await claims(me)).map((c) => c.mission), ['meal']);
  } finally {
    await sql('DELETE FROM doors WHERE id = $1', [door]);
  }
});

test('two sales at once complete a mission once', { skip }, async () => {
  const { me } = await playerWith(['fish_sales']);
  const door = await shop();
  try {
    await sql("INSERT INTO inventory_items VALUES ($1, 'fish', 5)", [me.characterId]);
    const sales = await Promise.all(
      [1, 2, 3, 4, 5].map(() => call(inventory, 'Sell', { ...me, doorId: door, item: 'fish' })),
    );
    assert.ok(sales.every((s) => s.status === 1));
    assert.equal(sales.flatMap((s) => s.progress.notes).length, 1, 'told once');
    assert.deepEqual((await claims(me)).map((c) => c.mission), ['fish_sales']);
    assert.deepEqual((await movements(me)).map((m) => Number(m.amount)), [60]);
    assert.equal(await cash(me), 500 + 5 * 8 + 60);
  } finally {
    await sql('DELETE FROM doors WHERE id = $1', [door]);
  }
});

test('only what was done today counts', { skip }, async () => {
  const { me } = await playerWith(['fish_sales']);
  const door = await shop();
  try {
    await sql("INSERT INTO inventory_items VALUES ($1, 'fish', 2)", [me.characterId]);
    await sql(
      "INSERT INTO facts (character_id, kind, amount, created_at) VALUES ($1, 'fish_sold', 4, NOW() - INTERVAL '2 days')",
      [me.characterId],
    );
    const sold = await call(inventory, 'Sell', { ...me, doorId: door, item: 'fish' });
    assert.deepEqual(sold.progress.notes, [], 'four old sales are not four today');
    await sql("INSERT INTO facts (character_id, kind, amount) VALUES ($1, 'fish_sold', 3)", [me.characterId]);
    const last = await call(inventory, 'Sell', { ...me, doorId: door, item: 'fish' });
    assert.equal(last.progress.notes.length, 1);
  } finally {
    await sql('DELETE FROM doors WHERE id = $1', [door]);
  }
});

test('finishing the three of the day pays a bonus, once', { skip }, async () => {
  const { me, today } = await playerWith(['meal']);
  const door = await shop();
  try {
    for (const other of today.filter((m) => m.id !== 'meal')) {
      await sql("INSERT INTO mission_claims (character_id, day, mission, paid) VALUES ($1, $2, $3, 1)", [
        me.characterId, cityDay(), other.id,
      ]);
    }
    const bought = await call(inventory, 'Buy', { ...me, doorId: door, item: 'sandwich' });
    assert.equal(bought.progress.notes.length, 2);
    assert.equal(Number(bought.cash), 500 - 8 + 60 + ALL_DONE_BONUS);
    await call(inventory, 'Buy', { ...me, doorId: door, item: 'sandwich' });
    assert.equal((await claims(me)).filter((c) => c.mission === BONUS_CLAIM).length, 1);
    assert.equal(await cash(me), 500 - 16 + 60 + ALL_DONE_BONUS);
  } finally {
    await sql('DELETE FROM doors WHERE id = $1', [door]);
  }
});
