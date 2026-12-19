const test = require('node:test');
const assert = require('node:assert');
const { MODELS, VehicleAction, PlaceKind, fuelAfter, repairCost, vehicleOptions, vehicleDenial, vehicleMenu, conditionOf } =
  require('../dist/vehicles/vehicle.rules');

const nowhere = () => ({ person: false, vehicle: false });
const base = {
  owner: false, hasKey: false, locked: true, impounded: false,
  near: true, place: nowhere, missingFuel: 10, damaged: true,
};

test('driving and idling burn fuel, junk reports do not', () => {
  const car = MODELS.premier;
  assert.equal(fuelAfter(10, car, 1000, 0), 7);
  assert.ok(fuelAfter(10, car, 0, 90) < 10);
  assert.equal(fuelAfter(1, car, 5000, 0), 0);
  for (const bad of [-100, NaN, 1e9]) assert.equal(fuelAfter(10, car, bad, bad), 10);
});

test('repairing costs more the worse it is', () => {
  const fine = { health: 1000, panels: 0, doors: 0, lights: 0, tyres: 0 };
  assert.equal(repairCost(fine), 0);
  assert.equal(repairCost({ ...fine, health: 500, tyres: 3 }), 240);
});

test('a stranger cannot do anything with a locked car', () => {
  assert.deepEqual(vehicleOptions(base), []);
  assert.deepEqual(vehicleOptions({ ...base, locked: false }), [VehicleAction.TRUNK]);
});

test('a copy of the key locks and unlocks, only the owner manages it', () => {
  assert.deepEqual(vehicleOptions({ ...base, hasKey: true }), [VehicleAction.UNLOCK]);
  assert.deepEqual(vehicleOptions({ ...base, owner: true }), [
    VehicleAction.UNLOCK, VehicleAction.GIVE_KEY, VehicleAction.CHANGE_LOCKS,
  ]);
});

test('services depend on where the vehicle is, towing on where the person is', () => {
  const at = (kind, who) => (k) => ({ person: who === 'person' && k === kind, vehicle: who === 'vehicle' && k === kind });
  const mine = { ...base, owner: true };
  assert.ok(vehicleOptions({ ...mine, place: at(PlaceKind.FUEL, 'vehicle') }).includes(VehicleAction.REFUEL));
  assert.equal(vehicleDenial(VehicleAction.REFUEL, { ...mine, place: at(PlaceKind.FUEL, 'person') }) !== null, true);
  assert.equal(vehicleDenial(VehicleAction.TOW, { ...mine, near: false, impounded: true, place: at(PlaceKind.DEPOT, 'person') }), null);
  assert.equal(vehicleDenial(VehicleAction.SELL, { ...base, place: at(PlaceKind.DEALER, 'vehicle') }), 'No es tuyo');
});

const denied = (s, action) => vehicleMenu(s).find((m) => m.action === action).denied;
const fuelHere = (k) => ({ person: k === PlaceKind.FUEL, vehicle: k === PlaceKind.FUEL });
const mineHere = { ...base, owner: true, locked: false };

test('the menu lists every action but towing, each with its reason when it cannot be done', () => {
  const menu = vehicleMenu(base);
  assert.equal(menu.length, 8);
  assert.equal(menu.some((m) => m.action === VehicleAction.TOW), false);
  assert.deepEqual(vehicleMenu(mineHere).filter((m) => m.denied === null).map((m) => m.action), [
    VehicleAction.LOCK, VehicleAction.TRUNK, VehicleAction.GIVE_KEY, VehicleAction.CHANGE_LOCKS,
  ]);
});

test('each reason a button is off is told', () => {
  const impounded = { ...mineHere, impounded: true };
  for (const a of vehicleMenu(impounded)) assert.equal(a.denied, 'Está en el depósito');
  for (const a of vehicleMenu({ ...mineHere, near: false })) assert.equal(a.denied, 'Acércate al vehículo');
  assert.equal(denied(base, VehicleAction.UNLOCK), 'No tienes la llave');
  assert.equal(denied(base, VehicleAction.LOCK), 'No tienes la llave');
  assert.equal(denied({ ...mineHere, locked: true }, VehicleAction.LOCK), 'Ya está así');
  assert.equal(denied(mineHere, VehicleAction.UNLOCK), 'Ya está así');
  assert.equal(denied(base, VehicleAction.TRUNK), 'Está cerrado con llave');
  assert.equal(denied(mineHere, VehicleAction.REFUEL), 'Lleva el vehículo a una gasolinera');
  assert.equal(denied({ ...mineHere, place: fuelHere, missingFuel: 0.5 }, VehicleAction.REFUEL), 'El depósito está lleno');
  assert.equal(denied({ ...mineHere, place: fuelHere }, VehicleAction.REFUEL), null);
  assert.equal(denied(mineHere, VehicleAction.REPAIR), 'Lleva el vehículo al taller');
  const shop = (k) => ({ person: k === PlaceKind.WORKSHOP, vehicle: k === PlaceKind.WORKSHOP });
  assert.equal(denied({ ...mineHere, place: shop, damaged: false }, VehicleAction.REPAIR), 'No necesita reparación');
  for (const a of [VehicleAction.GIVE_KEY, VehicleAction.CHANGE_LOCKS, VehicleAction.SELL]) {
    assert.equal(denied({ ...base, hasKey: true }, a), 'No es tuyo');
  }
  assert.equal(denied(mineHere, VehicleAction.SELL), 'Llévalo al concesionario');
});

test('condition runs from 0 to 100', () => {
  assert.equal(conditionOf(1000), 100);
  assert.equal(conditionOf(300), 0);
  assert.equal(conditionOf(5000), 100);
  assert.equal(conditionOf(0), 0);
});
