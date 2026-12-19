const test = require('node:test');
const assert = require('node:assert');
const { refilled, loadFor, freightPay, SHOP_FLOOR, REFILL_SECONDS, CUSTOMER_SECONDS, SHOP_SETTLES, SHOP_CAPACITY, MIN_LOAD } = require('../dist/supply/supply.rules');

test('an emptying shop refills itself slowly, only up to the floor', () => {
  assert.deepEqual(refilled({ units: 0, elapsed: REFILL_SECONDS * 2 + 10 }), { units: 2, used: REFILL_SECONDS * 2 });
  assert.equal(refilled({ units: 0, elapsed: 1_000_000 }).units, SHOP_FLOOR);
  assert.deepEqual(refilled({ units: 12, elapsed: 500 }), { units: 12, used: 500 });
});

test('a truck takes what fits and pays better for crates people packed', () => {
  assert.equal(loadFor(0), 10);
  assert.equal(loadFor(28), 2);
  assert.ok(freightPay(1000, 10, 10) > freightPay(1000, 0, 10));
});

test('customers buy one unit every three minutes down to twelve, so a full shop always opens up', () => {
  assert.equal(CUSTOMER_SECONDS, 180);
  assert.deepEqual(refilled({ units: 30, elapsed: 100 }), { units: 30, used: 0 }, 'not yet a whole unit');
  assert.deepEqual(refilled({ units: 30, elapsed: 400 }), { units: 28, used: 360 }, 'the 40 s left stay on the clock');
  assert.deepEqual(refilled({ units: 30, elapsed: 3600 * 5 }), { units: SHOP_SETTLES, used: 3600 * 5 });
  assert.deepEqual(refilled({ units: 13, elapsed: 1000 }), { units: 12, used: 1000 });
  assert.deepEqual(refilled({ units: 12, elapsed: 99999 }), { units: 12, used: 99999 }, 'twelve is left alone');
  assert.deepEqual(refilled({ units: 8, elapsed: 99999 }), { units: 8, used: 99999 }, 'between five and twelve nothing moves');
  // The two never fight: below five it refills, above twelve it sells.
  assert.equal(refilled({ units: 2, elapsed: 99999 }).units, SHOP_FLOOR);
  assert.equal(refilled({ units: 20, elapsed: 99999 }).units, SHOP_SETTLES);
  // A shop left alone is always worth a truck.
  assert.ok(loadFor(refilled({ units: SHOP_CAPACITY, elapsed: 3600 }).units) >= MIN_LOAD);
});
