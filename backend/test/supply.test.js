// Needs a running backend and DATABASE_URL (to set shelves and skip waiting times).
const test = require('node:test');
const assert = require('node:assert');
const { supply, economy, inventory, call, player, quiet, sql } = require('./support');
const { WAREHOUSE, HARVEST_PAY } = require('../dist/supply/supply.rules');

const skip = !process.env.DATABASE_URL;
const at = (who, method, position) => call(supply, method, { ...who, at: position });
const cash = async (who) => Number((await call(economy, 'GetBalance', who)).cash);

async function newShop() {
  const [door] = await sql(
    `INSERT INTO doors (name, out_x, out_y, out_z, out_angle, in_x, in_y, in_z, in_angle, in_interior, interior_name)
     VALUES ('Prueba de cadena', 2000, -2000, 13, 0, 0, 0, 0, 0, 17, 'Tienda 24/7') RETURNING id`,
  );
  return door.id;
}
const shelves = async (id) => (await sql('SELECT units FROM shop_stock WHERE door_id = $1', [id]))[0]?.units;

test('crates are packed one at a time, at the warehouse', { skip }, async () => {
  const me = await player();
  await sql('UPDATE warehouse SET stock = 0');
  assert.equal((await at(me, 'Harvest', { x: 0, y: 0, z: 0 })).status, 6);
  const both = await Promise.all([at(me, 'Harvest', WAREHOUSE), at(me, 'Harvest', WAREHOUSE)]);
  assert.deepEqual(both.map((r) => r.status).sort(), [1, 10]);
  assert.equal(await cash(me), 500 + HARVEST_PAY);
});

test('a freight stocks the shop once and is paid once', { skip }, async () => {
  const me = await quiet(await player());
  const shop = await newShop();
  try {
    await sql('INSERT INTO shop_stock (door_id, units) VALUES ($1, 0)', [shop]);
    // Every other food shop counts as full, so the truck goes to this one.
    await sql(
      `INSERT INTO shop_stock (door_id, units) SELECT id, 30 FROM doors WHERE id <> $1
       ON CONFLICT (door_id) DO UPDATE SET units = 30`,
      [shop],
    );
    await sql('UPDATE warehouse SET stock = 4');
    const order = await at(me, 'StartFreight', WAREHOUSE);
    assert.equal(order.status, 1);
    assert.equal(order.units, 10);
    assert.equal((await sql('SELECT stock FROM warehouse'))[0].stock, 0);
    assert.equal((await at(me, 'FinishFreight', order.position)).status, 6, 'too fast');
    await sql('UPDATE freights SET not_before = NOW() WHERE character_id = $1', [me.characterId]);
    const finish = () => call(supply, 'FinishFreight', { ...me, at: order.position, condition: 100 });
    const done = await Promise.all([finish(), finish()]);
    assert.deepEqual(done.map((r) => r.status).sort(), [1, 5]);
    assert.equal(await shelves(shop), 10);
    assert.equal(await cash(me), 500 + Number(order.pay));
  } finally {
    await sql('DELETE FROM doors WHERE id = $1', [shop]);
    await sql('DELETE FROM shop_stock');
  }
});

test('food runs out, and a refused purchase costs nothing', { skip }, async () => {
  const me = await quiet(await player());
  const shop = await newShop();
  try {
    await sql('INSERT INTO shop_stock (door_id, units) VALUES ($1, 1)', [shop]);
    const buy = (item) => call(inventory, 'Buy', { ...me, doorId: shop, item });
    assert.equal((await buy('sandwich')).status, 1);
    assert.equal((await buy('sandwich')).status, 6);
    assert.equal((await buy('medkit')).status, 1, 'medicine is not food');
    assert.equal(await cash(me), 500 - 8 - 60);
  } finally {
    await sql('DELETE FROM doors WHERE id = $1', [shop]);
  }
});

test('a dropped freight returns its crates', { skip }, async () => {
  const me = await player();
  const shop = await newShop();
  try {
    await sql('INSERT INTO shop_stock (door_id, units) VALUES ($1, 0)', [shop]);
    await sql('UPDATE warehouse SET stock = 7');
    await at(me, 'StartFreight', WAREHOUSE);
    await at(me, 'CancelFreight', WAREHOUSE);
    assert.equal((await sql('SELECT stock FROM warehouse'))[0].stock, 7);
  } finally {
    await sql('DELETE FROM doors WHERE id = $1', [shop]);
  }
});
