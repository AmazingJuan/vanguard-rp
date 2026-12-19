// The same vectors are checked by the game server's tests (world_clock_test.cpp).
const test = require('node:test');
const assert = require('node:assert');
const { gameTime, isNight, skyAt, weatherOfSlot, untilWeatherChange, clockText } = require('../dist/world/clock.rules');

const LETTER = { clear: 'C', cloudy: 'N', rain: 'R', fog: 'F' };

test('the weather of each half hour is worked out, not drawn', () => {
  let slots = '';
  for (let i = 0n; i < 48n; i++) slots += LETTER[weatherOfSlot(i)];
  assert.equal(slots, 'CNCCNCRRCCNCCFCCFNNCCCCNCCCNFCCNCCRFNRCCFCCCCCCN');
  assert.equal(LETTER[weatherOfSlot(1000000n)], 'C');
  assert.equal(LETTER[weatherOfSlot(987654321n)], 'F');
  assert.equal(LETTER[weatherOfSlot(1000000000000n)], 'C');
  assert.equal(LETTER[weatherOfSlot(9007199254740993n)], 'C', 'beyond 2^53 nothing is lost');
});

test('a game day lasts two real hours', () => {
  assert.deepEqual(gameTime(0n), { hour: 0, minute: 0 });
  assert.deepEqual(gameTime(5n), { hour: 0, minute: 1 });
  assert.deepEqual(gameTime(3600n), { hour: 12, minute: 0 });
  assert.deepEqual(gameTime(7199n), { hour: 23, minute: 59 });
  assert.deepEqual(gameTime(7200n), { hour: 0, minute: 0 });
  assert.deepEqual(gameTime(1800000123n), { hour: 0, minute: 24 });
  assert.equal(clockText(gameTime(3665n)), '12:13');
});

test('night is from eight in the evening to six in the morning', () => {
  assert.ok(isNight({ hour: 20, minute: 0 }) && isNight({ hour: 3, minute: 0 }) && isNight({ hour: 5, minute: 59 }));
  assert.ok(!isNight({ hour: 6, minute: 0 }) && !isNight({ hour: 19, minute: 59 }));
});

test('the sky says what comes next and when', () => {
  const sky = skyAt(new Date(5 * 1800 * 1000 + 600 * 1000));
  assert.equal(sky.weather, weatherOfSlot(5n));
  assert.equal(sky.next, weatherOfSlot(6n));
  assert.equal(sky.secondsToChange, 1200);
  assert.equal(untilWeatherChange(0n), 1800);
});

test('rain and fog stay rare, and the rest is mostly clear', () => {
  const seen = { clear: 0, cloudy: 0, rain: 0, fog: 0 };
  for (let i = 0n; i < 20000n; i++) seen[weatherOfSlot(i)]++;
  assert.ok(seen.clear > 11000 && seen.rain > 0 && seen.fog > 0 && seen.rain + seen.fog < 5000);
});
