// Needs a running backend and DATABASE_URL (to skip waiting times).
const test = require('node:test');
const assert = require('node:assert');
const { guide, jobs, call, player, sql } = require('./support');
const { DEPOT } = require('../dist/jobs/job.rules');
const { stepFor, GuideEvent, GuideStep } = require('../dist/guide/guide.rules');

const skip = !process.env.DATABASE_URL;
const step = async (who, event = GuideEvent.NONE) => (await call(guide, 'Advance', { ...who, event })).step;
const number = (value) => (typeof value === 'string' ? GuideStep[value.replace('GUIDE_STEP_', '')] : value);

test('working counts even before saying anything', () => {
  const nothing = { spoken: false, skipped: false, carrying: false, delivered: 0 };
  assert.equal(stepFor(nothing), GuideStep.SPEAK);
  assert.equal(stepFor({ ...nothing, carrying: true }), GuideStep.DELIVER);
  assert.equal(stepFor({ ...nothing, delivered: 1 }), GuideStep.DONE);
});

test('a new character is led from hello to their first pay', { skip }, async () => {
  const me = await player();
  assert.equal(number(await step(me)), GuideStep.SPEAK);
  assert.equal(number(await step(me, GuideEvent.SPOKE)), GuideStep.DEPOT);
  const order = await call(jobs, 'StartDelivery', { ...me, at: DEPOT });
  assert.equal(number(await step(me)), GuideStep.DELIVER);
  await call(jobs, 'CancelDelivery', { ...me, at: DEPOT });
  assert.equal(number(await step(me)), GuideStep.DEPOT, 'giving up goes back a step');
  const again = await call(jobs, 'StartDelivery', { ...me, at: DEPOT });
  assert.equal(again.destination, order.destination, 'the first one is always the closest');
  await sql('UPDATE deliveries SET not_before = NOW() WHERE character_id = $1', [me.characterId]);
  await call(jobs, 'FinishDelivery', { ...me, at: again.position });
  assert.equal(number(await step(me)), GuideStep.DONE);
});

test('the guide can be skipped and is only for its owner', { skip }, async () => {
  const me = await player();
  const other = await player();
  const stolen = await call(guide, 'Advance', { ...other, characterId: me.characterId, event: GuideEvent.SKIP });
  assert.equal(stolen.status, 5);
  assert.equal(number(await step(me)), GuideStep.SPEAK);
  assert.equal(number(await step(me, GuideEvent.SKIP)), GuideStep.DONE);
});
