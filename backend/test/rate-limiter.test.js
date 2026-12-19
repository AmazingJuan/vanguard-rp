const test = require('node:test');
const assert = require('node:assert');
const { RateLimiter } = require('../dist/common/rate-limiter');

test('blocks after the limit and recovers when the window passes', () => {
  let now = 0;
  const limiter = new RateLimiter(2, 1000, () => now);
  assert.equal(limiter.attempt('a'), true);
  assert.equal(limiter.attempt('a'), true);
  assert.equal(limiter.attempt('a'), false);
  assert.equal(limiter.attempt('b'), true);
  now = 1001;
  assert.equal(limiter.attempt('a'), true);
});
