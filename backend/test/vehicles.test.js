// Needs a running backend and DATABASE_URL (to give money and move things).
const test = require('node:test');
const assert = require('node:assert');
const { vehicles, economy, inventory, call, player, sql } = require('./support');
const { PLACES, PlaceKind, TOW_FEE, FUEL_PRICE, MODELS } = require('../dist/vehicles/vehicle.rules');

const skip = !process.env.DATABASE_URL;
const place = (kind) => PLACES.find((p) => p.kind === kind).position;
const cash = async (who) => Number((await call(economy, 'GetBalance', who)).cash);
// Through the ledger, so that balances keep matching it.
const rich = async (who) => {
  await sql(
    `INSERT INTO money_movements (to_character_id, to_wallet, amount, reason)
     SELECT id, 'cash', 20000 - cash, 'test' FROM characters WHERE id = $1`,
    [who.characterId],
  );
  await sql('UPDATE characters SET cash = 20000 WHERE id = $1', [who.characterId]);
};

const stateAt = (position, extra = {}) => ({
  position, angle: 0, health: 1000, panels: 0, doors: 0, lights: 0, tyres: 0, ...extra,
});
const next = (who, id, position, extra) => ({ ...who, vehicleId: id, at: position, state: stateAt(position, extra) });
const use = (who, id, position, action, more = {}, extra) =>
  call(vehicles, 'UseVehicle', { vehicle: next(who, id, position, extra), action, ...more });

async function owner(key = 'premier') {
  const me = await player();
  await rich(me);
  const res = await call(vehicles, 'BuyVehicle', { ...me, key, at: place(PlaceKind.DEALER) });
  assert.equal(res.status, 1, res.message);
  return { me, id: res.vehicle.id, spot: res.vehicle.state.position };
}

test('a vehicle is bought once, at the dealer, with money', { skip }, async () => {
  const me = await player();
  const at = place(PlaceKind.DEALER);
  assert.equal((await call(vehicles, 'BuyVehicle', { ...me, key: 'premier', at })).status !== 1, true, 'no money');
  await rich(me);
  assert.equal((await call(vehicles, 'BuyVehicle', { ...me, key: 'premier', at: { x: 0, y: 0, z: 0 } })).status, 6);
  const both = await Promise.all([1, 2].map(() => call(vehicles, 'BuyVehicle', { ...me, key: 'premier', at })));
  assert.deepEqual(both.map((r) => r.status).sort(), [1, 3]);
  assert.equal(await cash(me), 20000 - MODELS.premier.price);
});

test('only key holders lock it, and a locked trunk stays shut', { skip }, async () => {
  const { me, id, spot } = await owner();
  const other = await player();
  assert.notEqual((await use(other, id, spot, 'VEHICLE_ACTION_UNLOCK')).status, 1);
  assert.notEqual((await call(vehicles, 'GetTrunk', next(other, id, spot))).status, 1);
  await use(me, id, spot, 'VEHICLE_ACTION_GIVE_KEY', { targetCharacterId: other.characterId });
  const unlocked = await use(other, id, spot, 'VEHICLE_ACTION_UNLOCK');
  assert.equal(unlocked.status, 1, unlocked.message);
  assert.equal(unlocked.vehicle.locked, false);
  await use(me, id, spot, 'VEHICLE_ACTION_CHANGE_LOCKS');
  assert.notEqual((await use(other, id, spot, 'VEHICLE_ACTION_LOCK')).status, 1);
});

test('what goes in the trunk is taken out once', { skip }, async () => {
  const { me, id, spot } = await owner();
  await use(me, id, spot, 'VEHICLE_ACTION_UNLOCK');
  await sql("INSERT INTO inventory_items VALUES ($1, 'sandwich', 1)", [me.characterId]);
  const move = (who, intoTrunk) =>
    call(vehicles, 'MoveTrunk', { vehicle: next(who, id, spot), item: 'sandwich', intoTrunk });
  await sql("INSERT INTO held_items VALUES ($1, 'sandwich')", [me.characterId]);
  assert.notEqual((await call(vehicles, 'GetTrunk', next(me, id, spot))).handModel, 0);
  assert.equal((await move(me, true)).status, 1);
  assert.equal((await call(vehicles, 'GetTrunk', next(me, id, spot))).handModel, 0, 'stored: out of the hand');
  const other = await player();
  const taken = await Promise.all([move(me, false), move(other, false)]);
  assert.equal(taken.filter((r) => r.status === 1).length, 1);
  const carried = async (who) => (await call(inventory, 'GetInventory', who)).items.length;
  assert.equal((await carried(me)) + (await carried(other)), 1);
});

test('fuel is burnt by driving and bought at a station', { skip }, async () => {
  const { me, id } = await owner();
  const pump = place(PlaceKind.FUEL);
  const report = await call(vehicles, 'ReportVehicles', {
    reports: [{ vehicleId: id, state: stateAt(pump), metres: 5000, engineSeconds: 0 }],
  });
  assert.equal(report.vehicles[0].fuel, MODELS.premier.tank - 15);
  const price = 15 * FUEL_PRICE;
  assert.notEqual((await use(me, id, pump, 'VEHICLE_ACTION_REFUEL', { amount: 1 })).status, 1, 'stale price');
  const before = await cash(me);
  const full = await use(me, id, pump, 'VEHICLE_ACTION_REFUEL', { amount: price });
  assert.equal(full.status, 1, full.message);
  assert.equal(full.vehicle.fuel, MODELS.premier.tank);
  assert.equal(await cash(me), before - price);
});

test('damage stays, and a wreck waits at the depot until the tow is paid', { skip }, async () => {
  const { me, id, spot } = await owner();
  const damaged = await call(vehicles, 'ReportVehicles', {
    reports: [{ vehicleId: id, state: stateAt(spot, { health: 600, tyres: 5 }) }],
  });
  assert.equal(damaged.vehicles[0].state.health, 600);
  await call(vehicles, 'ReportVehicles', { reports: [{ vehicleId: id, state: stateAt(spot), destroyed: true }] });
  assert.notEqual((await use(me, id, spot, 'VEHICLE_ACTION_LOCK')).status, 1);
  const before = await cash(me);
  const towed = await use(me, id, place(PlaceKind.DEPOT), 'VEHICLE_ACTION_TOW');
  assert.equal(towed.status, 1, towed.message);
  assert.equal(towed.vehicle.impounded, false);
  assert.equal(towed.vehicle.state.health, 1000);
  assert.equal(await cash(me), before - TOW_FEE);
});

test('selling needs an empty trunk and pays half, once', { skip }, async () => {
  const { me, id } = await owner();
  const lot = place(PlaceKind.DEALER);
  const before = await cash(me);
  const sold = await Promise.all([1, 2].map(() => use(me, id, lot, 'VEHICLE_ACTION_SELL')));
  assert.equal(sold.filter((r) => r.status === 1).length, 1);
  assert.equal(await cash(me), before + MODELS.premier.price / 2);
});

const describe = (who, id, position) => call(vehicles, 'DescribeVehicle', next(who, id, position));
const ACTIONS = { LOCK: 1, UNLOCK: 2, TRUNK: 3, REFUEL: 4, REPAIR: 5 };
const offered = (res, name) => res.options.find((o) => o.action === ACTIONS[name.replace('VEHICLE_ACTION_', '')]);

test('describing lists every action, the impossible ones with their reason', { skip }, async () => {
  const { me, id, spot } = await owner();
  const here = await describe(me, id, spot);
  assert.equal(here.status, 1, here.message);
  assert.equal(here.options.length, 8);
  assert.equal(offered(here, 'VEHICLE_ACTION_LOCK').denied, 'Ya está así');
  assert.equal(offered(here, 'VEHICLE_ACTION_UNLOCK').denied, '');
  assert.equal(offered(here, 'VEHICLE_ACTION_REFUEL').denied, 'Lleva el vehículo a una gasolinera');
  assert.equal(offered(here, 'VEHICLE_ACTION_REPAIR').denied, 'Lleva el vehículo al taller');
  assert.equal(here.owned, true);
  assert.equal(here.trunkCapacity, 30);
  const far = await call(vehicles, 'DescribeVehicle', { ...me, vehicleId: id, at: { x: 0, y: 0, z: 0 } });
  assert.equal(offered(far, 'VEHICLE_ACTION_LOCK').denied, 'Acércate al vehículo');
  // A button off is not security: using it is refused all the same.
  assert.notEqual((await use(me, id, spot, 'VEHICLE_ACTION_REFUEL', { amount: 0 })).status, 1);
});

test('a stranger sees the model and that it is shut, not the owner, keys, fuel or trunk', { skip }, async () => {
  const { me, id, spot } = await owner();
  const friend = await player();
  await use(me, id, spot, 'VEHICLE_ACTION_GIVE_KEY', { targetCharacterId: friend.characterId });
  const mine = await describe(me, id, spot);
  assert.equal(mine.keyNames.length, 1);
  assert.equal((await describe(friend, id, spot)).keyNames.length, 0, 'only the owner sees who has keys');
  const stranger = await player();
  const res = await describe(stranger, id, spot);
  assert.equal(res.status, 1, res.message);
  assert.equal(res.name, 'Premier');
  assert.equal(res.locked, true);
  assert.equal(res.owned, false);
  assert.equal(res.hasKey, false);
  assert.equal(res.title, 'Premier');
  assert.deepEqual(res.keyNames, []);
  assert.equal(res.trunkCapacity, 0);
  assert.equal(res.trunkUsed, 0);
  assert.equal(res.tank, 0);
  assert.equal(offered(res, 'VEHICLE_ACTION_UNLOCK').denied, 'No tienes la llave');
  assert.equal(offered(res, 'VEHICLE_ACTION_TRUNK').denied, 'Está cerrado con llave');
  assert.equal(JSON.stringify(res).includes(me.characterId), false);
  assert.ok(res.options.every((o) => Number(o.amount) === 0), 'no price gives away its fuel or damage');
  assert.ok(mine.options.some((o) => Number(o.amount) > 0), 'the owner does see prices');
});
