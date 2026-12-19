const test = require('node:test');
const assert = require('node:assert');
const { DoorAction: A, doorOptions, doorDenial } = require('../dist/world/door.rules');

const visitor = (extra = {}) => ({ characterId: 'me', staffLevel: 0, hasKey: false, ...extra });
const door = (extra = {}) => ({ price: 0, ownerId: null, locked: false, ...extra });

test('a passer-by can only enter an open door, or buy one that is for sale', () => {
  assert.deepEqual(doorOptions(door(), visitor()), [A.ENTER]);
  assert.deepEqual(doorOptions(door({ price: 100 }), visitor()), [A.ENTER, A.BUY]);
  assert.deepEqual(doorOptions(door({ locked: true, ownerId: 'other', price: 100 }), visitor()), []);
  assert.match(doorDenial(A.ENTER, door({ locked: true }), visitor()), /llave/);
});

test('a key opens and locks; only the owner copies keys or sells', () => {
  const locked = door({ locked: true, ownerId: 'other' });
  assert.deepEqual(doorOptions(locked, visitor({ hasKey: true })), [A.ENTER, A.UNLOCK]);
  assert.deepEqual(doorOptions(door({ ownerId: 'me' }), visitor()), [
    A.ENTER, A.LOCK, A.GIVE_KEY, A.CHANGE_LOCKS, A.SELL,
  ]);
});

test('staff manage doors but do not walk through locked ones', () => {
  const options = doorOptions(door({ locked: true, ownerId: 'other' }), visitor({ staffLevel: 2 }));
  assert.deepEqual(options, [A.UNLOCK, A.SET_PRICE, A.DELETE]);
});
