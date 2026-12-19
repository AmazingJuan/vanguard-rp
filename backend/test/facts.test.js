// Needs a running backend and DATABASE_URL (to skip waiting times).
const test = require('node:test');
const assert = require('node:assert');
const { Client } = require('pg');
const { jobs, supply, inventory, call, player, sql } = require('./support');
const { DEPOT, FISHING_SPOT } = require('../dist/jobs/job.rules');
const { WAREHOUSE } = require('../dist/supply/supply.rules');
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
    await record(db, me.characterId, 'delivery', { at: { x: 1, y: 2 } });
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
    const order = await call(jobs, 'StartDelivery', { ...me, at: DEPOT });
    await sql('UPDATE deliveries SET not_before = NOW() WHERE character_id = $1', [me.characterId]);
    await call(jobs, 'FinishDelivery', { ...me, at: order.position });

    await call(supply, 'Harvest', { ...me, at: WAREHOUSE });

    await sql("INSERT INTO inventory_items VALUES ($1, 'rod', 1), ($1, 'fish', 1)", [me.characterId]);
    const cast = await call(jobs, 'Fish', { ...me, at: FISHING_SPOT });
    assert.equal(cast.status, 1);

    const buy = (item) => call(inventory, 'Buy', { ...me, doorId: door, item });
    await sql('INSERT INTO shop_stock (door_id, units) VALUES ($1, 5) ON CONFLICT (door_id) DO UPDATE SET units = 5', [door]);
    assert.equal((await buy('sandwich')).status, 1);
    assert.equal((await buy('medkit')).status, 1);
    assert.equal((await call(inventory, 'Sell', { ...me, doorId: door, item: 'fish' })).status, 1);
    await sql('UPDATE shop_stock SET units = 0, updated_at = NOW() WHERE door_id = $1', [door]);
    assert.equal((await buy('sandwich')).status, 6, 'no food left');

    const kinds = (await facts(me)).map((f) => f.kind);
    assert.deepEqual(kinds.filter((k) => k !== 'fish'), ['delivery', 'packing', 'food_bought', 'fish_sold']);
    assert.equal(kinds.filter((k) => k === 'fish').length, cast.itemName ? 1 : 0);
    const [context] = await sql('SELECT night, weather FROM facts WHERE character_id = $1 LIMIT 1', [me.characterId]);
    assert.equal(typeof context.night, 'boolean', 'it says whether it was night');
    assert.ok(['clear', 'cloudy', 'rain', 'fog'].includes(context.weather));
    const [first] = await facts(me);
    assert.equal(first.amount, 1);
    assert.ok(Math.abs(first.x - order.position.x) < 1, 'where it happened');
  } finally {
    await sql('DELETE FROM doors WHERE id = $1', [door]);
  }
});
