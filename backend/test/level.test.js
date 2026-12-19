// Rules need nothing; the rest needs a running backend and DATABASE_URL.
const test = require('node:test');
const assert = require('node:assert');
const { jobs, call, player, sql } = require('./support');
const { DEPOT } = require('../dist/jobs/job.rules');
const { MAX_LEVEL, XP_PER_UNIT, levelFor, xpForLevel, xpToNext } = require('../dist/facts/level.rules');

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

  await sql('UPDATE characters SET xp = 95 WHERE id = $1', [me.characterId]);
  const order = await call(jobs, 'StartDelivery', { ...me, at: DEPOT });
  await sql('UPDATE deliveries SET not_before = NOW() WHERE character_id = $1', [me.characterId]);
  const done = await call(jobs, 'FinishDelivery', { ...me, at: order.position });
  assert.equal(await xp(me), 105);
  assert.equal(done.progress.notes.length, 1);
  assert.match(done.progress.notes[0], /nivel 2/);
});

test('a refused action gives no experience', { skip }, async () => {
  const me = await player();
  await call(jobs, 'FinishDelivery', { ...me, at: DEPOT });
  assert.equal(await xp(me), 0);
});
