const test = require('node:test');
const assert = require('node:assert');
const { refilled, loadFor, freightPay, SHOP_FLOOR, REFILL_SECONDS } = require('../dist/supply/supply.rules');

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
