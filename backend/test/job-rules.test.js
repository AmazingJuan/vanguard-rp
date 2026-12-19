const test = require('node:test');
const assert = require('node:assert');
const { levelFor, deliveryPay, catchFor, firstDestination, DEPOT, DESTINATIONS, distance, MAX_LEVEL } = require('../dist/jobs/job.rules');

test('levels take longer each time and stop at the top', () => {
  assert.deepEqual([0, 4, 5, 19, 20, 45].map(levelFor), [0, 0, 1, 1, 2, 3]);
  assert.equal(levelFor(100_000), MAX_LEVEL);
});

test('pay grows with distance and experience', () => {
  assert.equal(deliveryPay(1000, 0), 60);
  assert.equal(deliveryPay(1000, 5), 90);
});

test('experience makes the big fish likelier and nothing else changes', () => {
  assert.equal(catchFor(0.05, 0), 'big_fish');
  assert.equal(catchFor(0.15, 0), 'fish');
  assert.equal(catchFor(0.15, 5), 'big_fish');
  assert.equal(catchFor(0.85, 5), null);
  assert.equal(catchFor(0.85, 5, true), 'fish', 'rain: fewer empty casts');
  assert.equal(catchFor(0.95, 5, true), null);
});

test('the first package goes to the closest address', () => {
  const metres = distance(DEPOT, firstDestination());
  assert.ok(DESTINATIONS.every((d) => distance(DEPOT, d) >= metres));
});
