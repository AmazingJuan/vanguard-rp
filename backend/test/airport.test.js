// The airport test mode: no database, only the numbers of the rules with the variable on.
const test = require('node:test');
const assert = require('node:assert');
const { execFileSync } = require('node:child_process');
const { readFileSync } = require('node:fs');
const { join } = require('node:path');

const read = (env) =>
  JSON.parse(
    execFileSync(
      process.execPath,
      ['-e', `
        const jobs = require('./dist/jobs/job.rules');
        console.log(JSON.stringify({
          depot: jobs.DEPOT, stops: jobs.DESTINATIONS, pier: jobs.FISHING_SPOT, pierRadius: jobs.FISHING_RADIUS,
          warehouse: require('./dist/supply/supply.rules').WAREHOUSE,
          hospital: require('./dist/character/character.rules').HOSPITAL.position,
          places: require('./dist/vehicles/vehicle.rules').PLACES,
          neighbours: require('./dist/neighbours/neighbours.rules').NEIGHBOURS.map((n) => ({ name: n.name, ...n.position })),
          reach: require('./dist/neighbours/neighbours.rules').TALK_REACH,
          doors: require('./dist/infrastructure/test-user.seeder').TEST_DOOR_SPOTS,
          inside: require('./dist/infrastructure/test-user.seeder').TEST_DOORS.map((d) => d.interior).sort(),
          interiors: Object.keys(require('./dist/world/interiors').INTERIORS).sort(),
        }))`],
      { cwd: join(__dirname, '..'), env: { ...process.env, RP_ENV: '', AIRPORT_TEST: 'false', ...env } },
    ).toString(),
  );

const apart = (a, b) => Math.hypot(a.x - b.x, a.y - b.y, a.z - b.z);
const city = read({});
const airport = read({ AIRPORT_TEST: 'true' });
const DOOR_REACH = 1.8;

test('with the test on, every place is at the airport, in production too; off, the city is as always', () => {
  const all = [airport.depot, airport.pier, airport.warehouse, airport.hospital, ...airport.stops,
    ...airport.places.map((p) => p.position), ...airport.neighbours, ...airport.doors];
  for (const p of all) {
    assert.ok(p.x > 1585 && p.x < 1758 && p.y > -2336 && p.y < -2239 && p.z > 13 && p.z < 14, JSON.stringify(p));
  }
  assert.ok(apart(city.warehouse, airport.warehouse) > 500);
  assert.deepEqual(read({ AIRPORT_TEST: 'true', RP_ENV: 'production' }), airport);
  assert.deepEqual(read({ RP_ENV: 'production' }), city);
});

test('there is a door to every interior', () => assert.deepEqual(airport.inside, airport.interiors));

test('nothing takes the F key from something else', () => {
  const spots = [airport.depot, airport.warehouse, ...airport.places.map((p) => p.position)];
  for (const [i, door] of airport.doors.entries()) {
    for (const other of airport.doors.slice(i + 1)) assert.ok(apart(door, other) > 2 * DOOR_REACH, door.name);
    for (const spot of spots) assert.ok(apart(door, spot) > 3 + DOOR_REACH, door.name);
    for (const mode of [city, airport]) {
      for (const n of mode.neighbours) assert.ok(apart(door, n) > mode.reach + DOOR_REACH, `${n.name}: ${door.name}`);
    }
  }
  for (const [i, spot] of spots.entries()) {
    for (const other of spots.slice(i + 1)) assert.ok(apart(spot, other) > 6);
  }
  for (const n of airport.neighbours) {
    assert.ok(spots.every((s) => apart(n, s) > airport.reach + DOOR_REACH), `${n.name} can be talked to`);
    assert.ok(apart(n, airport.pier) > airport.reach, `${n.name} leaves room to fish`);
  }
});

test('every shop interior of the backend has a counter in the game server', () => {
  const source = readFileSync(join(__dirname, '../../game-server/src/domain/shop_counter.hpp'), 'utf8');
  const counters = [...source.matchAll(/^\s*\{(\d+), /gm)].map((m) => Number(m[1]));
  const { SHOPS } = require('../dist/inventory/items');
  const { INTERIORS } = require('../dist/world/interiors');
  for (const name of Object.keys(SHOPS)) {
    assert.ok(INTERIORS[name], `${name} is an interior`);
    assert.ok(counters.includes(INTERIORS[name].interior), `${name} has a counter`);
  }
});

test('the game server has the same numbers', () => {
  const source = readFileSync(join(__dirname, '../../game-server/src/domain/places.hpp'), 'utf8');
  const point = (name) => {
    const [x, y, z] = source.match(new RegExp(`${name}\\{([^}]+)\\}`))[1].split(',').map(parseFloat);
    return { x, y, z };
  };
  const number = (name) => parseFloat(source.match(new RegExp(`${name} = ([\\d.]+)f`))[1]);
  assert.deepEqual(point('kCityWarehouse'), city.warehouse);
  assert.deepEqual(point('kTestWarehouse'), airport.warehouse);
  assert.deepEqual(point('kCityPier'), city.pier);
  assert.deepEqual(point('kTestPier'), airport.pier);
  assert.equal(number('kCityPierRadius'), city.pierRadius);
  assert.equal(number('kTestPierRadius'), airport.pierRadius);
});
