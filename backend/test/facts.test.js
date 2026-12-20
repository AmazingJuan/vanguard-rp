// Needs a running backend and DATABASE_URL (to skip waiting times).
const test = require('node:test');
const assert = require('node:assert');
const { Client } = require('pg');
const { inventory, call, player, sql, fishOnce, workOnce } = require('./support');
const { DEPOT } = require('../dist/jobs/job.rules');
const { record } = require('../dist/facts/facts');

const skip = !process.env.DATABASE_URL;
const facts = (who) =>
  sql('SELECT kind, amount, x, y FROM facts WHERE character_id = $1 ORDER BY id', [who.characterId]);

async function shop() {
  const [door] = await sql(
    `INSERT INTO doors (name, out_x, out_y, out_z, out_angle, in_x, in_y, in_z, in_angle, in_interior, interior_name)
     VALUES ('Prueba de hechos', 2000, -2000, 13, 0, 0, 0, 0, 0, 17, 'Tienda 24/7') RETURNING id`,
  );
  return door.id;
}

test('a fact undone with its transaction leaves no trace', { skip }, async () => {
  const me = await player();
  const db = new Client({ connectionString: process.env.DATABASE_URL });
  await db.connect();
  try {
    await db.query('BEGIN');
    await record(db, me.characterId, 'truck', { at: { x: 1, y: 2 } });
    assert.equal((await db.query('SELECT 1 FROM facts WHERE character_id = $1', [me.characterId])).rowCount, 1);
    await db.query('ROLLBACK');
  } finally {
    await db.end();
  }
  assert.deepEqual(await facts(me), []);
});

test('jobs and sales leave a fact each, and a refusal leaves none', { skip }, async () => {
  const me = await player();
  const door = await shop();
  try {
    await workOnce(me);

    await sql("INSERT INTO inventory_items VALUES ($1, 'rod', 1), ($1, 'fish', 1)", [me.characterId]);
    const cast = await fishOnce(me);
    assert.equal(cast.status, 1);
    assert.ok(cast.itemName);

    const buy = (item) => call(inventory, 'Buy', { ...me, doorId: door, item });
    assert.equal((await buy('sandwich')).status, 1);
    assert.equal((await buy('medkit')).status, 1);
    assert.equal((await call(inventory, 'Sell', { ...me, doorId: door, item: 'fish' })).status, 1);
    assert.equal((await buy('pirata')).status, 5, 'nobody sells that');

    const kinds = (await facts(me)).map((f) => f.kind);
    assert.deepEqual(kinds.filter((k) => k !== 'fish'), ['truck', 'food_bought', 'fish_sold']);
    assert.equal(kinds.filter((k) => k === 'fish').length, 1);
    const [context] = await sql('SELECT night, weather FROM facts WHERE character_id = $1 LIMIT 1', [me.characterId]);
    assert.equal(typeof context.night, 'boolean', 'it says whether it was night');
    assert.ok(['clear', 'cloudy', 'rain', 'fog'].includes(context.weather));
    const [first] = await facts(me);
    assert.equal(first.amount, 1);
    assert.ok(Math.abs(first.x - DEPOT.x) < 1, 'where it happened');
  } finally {
    await sql('DELETE FROM doors WHERE id = $1', [door]);
  }
});

test('shops never run out of food', { skip }, async () => {
  const me = await player();
  const door = await shop();
  try {
    await sql('INSERT INTO shop_stock (door_id, units) VALUES ($1, 0)', [door]); // left over from the food chain
    for (let i = 0; i < 3; i++) assert.equal((await call(inventory, 'Buy', { ...me, doorId: door, item: 'soda' })).status, 1);
    assert.equal((await call(inventory, 'GetShop', { ...me, doorId: door })).sellsFood, false, 'no count on the sign');
  } finally {
    await sql('DELETE FROM doors WHERE id = $1', [door]);
  }
});
