// Needs a running backend and DATABASE_URL (to skip waiting times).
const test = require('node:test');
const assert = require('node:assert');
const { jobs, economy, inventory, call, player, sql } = require('./support');
const { DEPOT, FISHING_SPOT } = require('../dist/jobs/job.rules');

const skip = !process.env.DATABASE_URL;
const at = (who, method, position) => call(jobs, method, { ...who, at: position });
const cash = async (who) => Number((await call(economy, 'GetBalance', who)).cash);

test('a delivery is paid once, only at its destination and not impossibly soon', { skip }, async () => {
  const me = await player();
  assert.equal((await at(me, 'StartDelivery', { x: 0, y: 0, z: 0 })).status, 6, 'not at the depot');
  const starts = await Promise.all([at(me, 'StartDelivery', DEPOT), at(me, 'StartDelivery', DEPOT)]);
  assert.deepEqual(starts.map((r) => r.status).sort(), [1, 3], 'one package at a time');
  const order = starts.find((r) => r.status === 1);

  assert.equal((await at(me, 'CurrentDelivery', DEPOT)).destination, order.destination);
  assert.equal((await at(me, 'FinishDelivery', DEPOT)).status, 6, 'wrong place');
  assert.equal((await at(me, 'FinishDelivery', order.position)).status, 6, 'too fast');
  await sql('UPDATE deliveries SET not_before = NOW() WHERE character_id = $1', [me.characterId]);
  const done = await Promise.all([at(me, 'FinishDelivery', order.position), at(me, 'FinishDelivery', order.position)]);
  assert.deepEqual(done.map((r) => r.status).sort(), [1, 5]);
  const paid = done.find((r) => r.status === 1);
  assert.equal(await cash(me), 500 + Number(paid.paid));
  assert.equal(Number(paid.paid), Number(order.pay) + Number(paid.tip) + Number(paid.rush), 'pay, rush and tip add up');
  assert.equal(Number(paid.rush), 0, 'a normal parcel has no rush');
});

test('a late or abandoned delivery pays nothing', { skip }, async () => {
  const me = await player();
  const order = await at(me, 'StartDelivery', DEPOT);
  await sql("UPDATE deliveries SET started_at = NOW() - INTERVAL '1 hour' WHERE character_id = $1", [me.characterId]);
  assert.equal((await at(me, 'FinishDelivery', order.position)).status, 6);
  await at(me, 'StartDelivery', DEPOT);
  await at(me, 'CancelDelivery', DEPOT);
  assert.equal((await at(me, 'CurrentDelivery', DEPOT)).status, 5);
  assert.equal(await cash(me), 500);
});

test('fishing needs a rod, the pier and patience', { skip }, async () => {
  const me = await player();
  assert.equal((await at(me, 'Hook', DEPOT)).status, 6);
  assert.equal((await at(me, 'Hook', FISHING_SPOT)).status, 5, 'no rod');
  await sql("INSERT INTO inventory_items VALUES ($1, 'rod', 1)", [me.characterId]);
  const casts = await Promise.all([at(me, 'Hook', FISHING_SPOT), at(me, 'Hook', FISHING_SPOT)]);
  assert.equal(casts.filter((r) => r.status === 1).length, 1, 'one cast per wait');
  assert.ok(casts.some((r) => r.status === 10 || r.status === 3));
});
