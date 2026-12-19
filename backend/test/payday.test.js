// Rules need nothing; the rest needs a running backend and DATABASE_URL.
const test = require('node:test');
const assert = require('node:assert');
const { characters, economy, call, player, sql } = require('./support');
const { cityDay } = require('../dist/missions/missions.rules');
const {
  MAX_CREDIT_SECONDS, PAYDAYS_PER_DAY, PAYDAY_SECONDS, activeCredit, paydayAmount,
} = require('../dist/payday/payday.rules');

const skip = !process.env.DATABASE_URL;
const here = { x: 100, y: 100, z: 10, interior: 0 };

test('the paycheck grows with the level, up to a ceiling', () => {
  assert.equal(paydayAmount(1), 110);
  assert.equal(paydayAmount(5), 150);
  assert.equal(paydayAmount(15), 250);
  assert.equal(paydayAmount(50), 250);
});

test('only movement counts, and never more than a minute per save', () => {
  assert.equal(activeCredit(30, here, here), 0, 'standing still');
  assert.equal(activeCredit(30, here, { ...here, x: 102 }), 0, 'a step is not playing');
  assert.equal(activeCredit(30, here, { ...here, x: 105 }), 30);
  assert.equal(activeCredit(30.9, here, { ...here, x: 105 }), 30);
  assert.equal(activeCredit(5000, here, { ...here, x: 105 }), MAX_CREDIT_SECONDS);
  assert.equal(activeCredit(30, here, { ...here, interior: 3 }), 30, 'going in counts');
  assert.equal(activeCredit(-4, here, { ...here, x: 105 }), 0);
  assert.equal(activeCredit(30, here, here, true), 30, 'working standing still counts');
  assert.equal(activeCredit(30, here, here, false), 0);
});

/// Saves the character at `x`, as the game server does every 30 seconds.
const save = (who, x, extra = {}) =>
  call(characters, 'SaveCharacterState', {
    ...who,
    health: 100,
    armor: 0,
    transform: { position: { x, y: 100, z: 10 }, angle: 0, interior: 0, virtualWorld: 0 },
    ...extra,
  });
const active = async (who) => (await sql('SELECT active_seconds FROM characters WHERE id = $1', [who.characterId]))[0].active_seconds;
const ago = (who, seconds) =>
  sql("UPDATE characters SET updated_at = NOW() - make_interval(secs => $2) WHERE id = $1", [who.characterId, seconds]);
const cash = async (who) => Number((await call(economy, 'GetBalance', who)).cash);

test('time played adds up only while moving', { skip }, async () => {
  const me = await player();
  await save(me, 100);
  await ago(me, 30);
  assert.equal((await save(me, 100)).status, 1);
  assert.equal(await active(me), 0, 'still');
  await ago(me, 30);
  await save(me, 120);
  assert.equal(await active(me), 30);
  await ago(me, 600);
  await save(me, 140);
  assert.equal(await active(me), 30 + MAX_CREDIT_SECONDS);
});

test('working standing still counts as playing', { skip }, async () => {
  const me = await player();
  await save(me, 100);
  await ago(me, 30);
  await sql("INSERT INTO facts (character_id, kind, amount) VALUES ($1, 'packing', 1)", [me.characterId]);
  await save(me, 100);
  assert.equal(await active(me), 30);
  await sql("UPDATE facts SET created_at = NOW() - INTERVAL '1 hour' WHERE character_id = $1", [me.characterId]);
  await ago(me, 30);
  await save(me, 100);
  assert.equal(await active(me), 30, 'nothing new since that save');
});

test('an hour of activity pays once, with the cash and the news', { skip }, async () => {
  const me = await player();
  await save(me, 100);
  await sql('UPDATE characters SET active_seconds = $2 WHERE id = $1', [me.characterId, PAYDAY_SECONDS - 20]);
  await ago(me, 30);
  const paid = await save(me, 120);
  assert.equal(Number(paid.cash), 500 + 110);
  assert.equal(paid.progress.notes.length, 1);
  assert.equal(paid.progress.notes[0].kind, 1, 'a money card');
  assert.equal(Number(paid.progress.notes[0].money), 110);
  assert.equal(await active(me), 10, 'what is left over carries on');
  assert.equal(await cash(me), 610);
  const quiet = await save(me, 140);
  assert.equal(Number(quiet.cash), 0, 'nothing paid, nothing to show');
  assert.deepEqual(quiet.progress.notes, []);
});

test('two saves at once pay one paycheck', { skip }, async () => {
  const me = await player();
  await save(me, 100);
  await sql('UPDATE characters SET active_seconds = $2 WHERE id = $1', [me.characterId, PAYDAY_SECONDS - 10]);
  await ago(me, 30);
  const both = await Promise.all([save(me, 120), save(me, 140)]);
  assert.equal(both.flatMap((r) => r.progress.notes).length, 1);
  assert.equal(await cash(me), 610);
  assert.equal((await sql('SELECT paid FROM paydays WHERE character_id = $1', [me.characterId]))[0].paid, 1);
});

test('three paychecks a day and no more, and the dead earn nothing', { skip }, async () => {
  const me = await player();
  await save(me, 100);
  await sql('INSERT INTO paydays (character_id, day, paid) VALUES ($1, $2, $3)', [me.characterId, cityDay(), PAYDAYS_PER_DAY]);
  await sql('UPDATE characters SET active_seconds = $2 WHERE id = $1', [me.characterId, PAYDAY_SECONDS - 10]);
  await ago(me, 30);
  const capped = await save(me, 120);
  assert.deepEqual(capped.progress.notes, []);
  assert.equal(await cash(me), 500);
  assert.equal(await active(me), PAYDAY_SECONDS - 10, 'nothing piles up');

  await sql('DELETE FROM paydays WHERE character_id = $1', [me.characterId]);
  await ago(me, 30);
  const dead = await save(me, 150, { dead: true });
  assert.deepEqual(dead.progress ?? { notes: [] }, { notes: [] });
  assert.equal(await cash(me), 500);
});

test('a stranger cannot save someone else\'s character', { skip }, async () => {
  const me = await player();
  const other = await player();
  const stolen = await save({ ...other, characterId: me.characterId }, 100);
  assert.equal(stolen.status, 5);
});
