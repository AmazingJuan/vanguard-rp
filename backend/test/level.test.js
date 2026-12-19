// Rules need nothing; the rest needs a running backend and DATABASE_URL.
const test = require('node:test');
const assert = require('node:assert');
const { jobs, call, player, sql } = require('./support');
const { DEPOT } = require('../dist/jobs/job.rules');
const { MAX_LEVEL, UNLOCKS, XP_PER_UNIT, levelFor, levelProgress, titleFor, unlocksAt, xpForLevel, xpToNext } = require('../dist/facts/level.rules');

const skip = !process.env.DATABASE_URL;

test('levels start at 1 and the cost of each one grows', () => {
  assert.deepEqual([1, 2, 3, 4, 5].map(xpForLevel), [0, 100, 300, 600, 1000]);
  assert.equal(levelFor(0), 1);
  assert.equal(levelFor(99), 1);
  assert.equal(levelFor(100), 2);
  assert.equal(levelFor(299), 2);
  assert.equal(levelFor(300), 3);
  assert.equal(levelFor(999), 4);
  assert.equal(levelFor(1000), 5);
  assert.equal(levelFor(xpForLevel(MAX_LEVEL)), MAX_LEVEL);
  assert.equal(levelFor(10 ** 9), MAX_LEVEL, 'there is a ceiling');
  assert.equal(xpToNext(40), 60);
  assert.equal(xpToNext(10 ** 9), undefined);
});

test('the bar fills inside the level and only announces what can be played', () => {
  assert.deepEqual(levelProgress(0), { level: 1, percent: 0 });
  assert.deepEqual(levelProgress(50), { level: 1, percent: 50 });
  assert.deepEqual(levelProgress(100), { level: 2, percent: 0 });
  assert.deepEqual(levelProgress(200), { level: 2, percent: 50 });
  assert.deepEqual(levelProgress(10 ** 9), { level: MAX_LEVEL, percent: 100 });
  assert.deepEqual(unlocksAt(2), [], 'urgent parcels do not exist yet');
  assert.ok(UNLOCKS.every((u, i) => i === 0 || UNLOCKS[i - 1].level <= u.level));
  assert.deepEqual(unlocksAt(3), ['encargos de gasolina y taller'], 'only what can be played is announced');
  assert.equal(unlocksAt(5).length, 1);
  const { ERRANDS } = require('../dist/errands/errands.rules');
  for (const level of [3, 5]) assert.ok(ERRANDS.some((e) => e.minLevel === level), `errands exist for level ${level}`);
  assert.equal(titleFor(9), undefined);
  assert.equal(titleFor(10), 'Conocido en la ciudad');
});

test('only work gives experience', () => {
  assert.deepEqual(
    [XP_PER_UNIT.delivery, XP_PER_UNIT.freight, XP_PER_UNIT.packing, XP_PER_UNIT.fish],
    [10, 20, 2, 3],
  );
  assert.equal(XP_PER_UNIT.fish_sold, 0);
  assert.equal(XP_PER_UNIT.food_bought, 0);
});

const xp = async (who) => (await sql('SELECT xp FROM characters WHERE id = $1', [who.characterId]))[0].xp;

test('facts add experience and crossing a level says so', { skip }, async () => {
  const me = await player();
  const first = await call(jobs, 'StartDelivery', { ...me, at: DEPOT });
  await sql('UPDATE deliveries SET not_before = NOW() WHERE character_id = $1', [me.characterId]);
  const one = await call(jobs, 'FinishDelivery', { ...me, at: first.position });
  assert.equal(await xp(me), 10);
  assert.deepEqual(one.progress.notes, []);
  assert.deepEqual(one.progress.xp, { gained: 10, level: 1, fromPercent: 0, toPercent: 10, leveledUp: false });

  await sql('UPDATE characters SET xp = 95 WHERE id = $1', [me.characterId]);
  const order = await call(jobs, 'StartDelivery', { ...me, at: DEPOT });
  await sql('UPDATE deliveries SET not_before = NOW() WHERE character_id = $1', [me.characterId]);
  const done = await call(jobs, 'FinishDelivery', { ...me, at: order.position });
  assert.equal(await xp(me), 105);
  assert.equal(done.progress.notes.length, 1);
  assert.equal(done.progress.notes[0].kind, 3, 'a level card');
  assert.equal(done.progress.notes[0].title, 'Nivel 2');
  assert.deepEqual(done.progress.xp, { gained: 10, level: 2, fromPercent: 95, toPercent: 100, leveledUp: true });
});

test('a refused action gives no experience', { skip }, async () => {
  const me = await player();
  await call(jobs, 'FinishDelivery', { ...me, at: DEPOT });
  assert.equal(await xp(me), 0);
});
