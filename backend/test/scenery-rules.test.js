const test = require('node:test');
const assert = require('node:assert');
const { LIMITS, emptyScenery, readMap } = require('../dist/world/scenery.rules');

const read = (source) => {
  const scenery = emptyScenery();
  const warnings = [];
  readMap('a.map', source, scenery, warnings);
  return { ...scenery, warnings };
};

test('objects take the defaults of the usual streamer', () => {
  const { objects, warnings } = read(`
    CreateObject(1280, 1.5, -2, 13, 0, 0, 90);
    new door = CreateDynamicObject(1238, 1, 2, 3, 0, 0, 0, 5, 3, -1, 40.0, 60.0);
  `);
  assert.deepEqual(warnings, []);
  assert.deepEqual(objects[0], {
    model: 1280, position: { x: 1.5, y: -2, z: 13 }, rotation: { x: 0, y: 0, z: 90 },
    interior: -1, virtualWorld: -1, streamDistance: 300, drawDistance: 0,
  });
  const { virtualWorld, interior, streamDistance, drawDistance } = objects[1];
  assert.deepEqual([virtualWorld, interior, streamDistance, drawDistance], [5, 3, 40, 60]);
});

test('labels keep commas, comment marks and line breaks in their text', () => {
  const { labels, warnings } = read(`
    Create3DTextLabel("Hola, // mundo\\n\\"Bar\\"", 0xF2C14EFF, 1, 2, 3, 20); // a note
    CreateDynamic3DTextLabel("x", -1, 1, 2, 3, 15, INVALID_PLAYER_ID, INVALID_VEHICLE_ID, 1);
  `);
  assert.deepEqual(warnings, []);
  assert.equal(labels[0].text, 'Hola, // mundo\n"Bar"');
  assert.equal(labels[0].colour, 0xf2c14eff);
  assert.equal(labels[0].virtualWorld, 0);
  assert.deepEqual([labels[1].colour, labels[1].testLos, labels[1].virtualWorld], [0xffffffff, true, -1]);
});

test('pickups, and block comments that keep the line numbers', () => {
  const { pickups, warnings } = read(`/*
    CreatePickup(1239, 1, 0, 0, 0);
  */
  CreatePickup(1239, 1, 1, 2, 3);
  RemoveBuildingForPlayer(playerid, 1, 0, 0, 0, 10);`);
  assert.deepEqual(pickups, [{ model: 1239, type: 1, position: { x: 1, y: 2, z: 3 }, virtualWorld: 0 }]);
  assert.deepEqual(warnings, ['a.map:5: no se entiende']);
});

test('a bad line is reported and the rest is still read', () => {
  const { objects, labels, warnings } = read(`
    CreateObject(1, 0, 0, 0, 0, 0, 0);
    CreateObject(1280, nada, 0, 0, 0, 0, 0);
    CreateObject(1280, 0, 0, 0);
    CreateObject(1280, 0, , 0, 0, 0, 0);
    CreateDynamic3DTextLabel("pegado", -1, 0, 0, 0, 15, playerid);
    toString(1);
    CreateObject(1280, 0, 0, 0, 0, 0, 0);
  `);
  assert.equal(objects.length, 1);
  assert.equal(labels.length, 0);
  assert.equal(warnings.length, 6, warnings.join('\n'));
  assert.match(warnings[0], /^a\.map:2: modelo/);
});

test('no more than the game can take', () => {
  const { pickups, warnings } = read('CreatePickup(1239, 1, 0, 0, 0);\n'.repeat(LIMITS.pickups + 1));
  assert.equal(pickups.length, LIMITS.pickups);
  assert.equal(warnings.length, 1);
});
