// Rules need nothing; the rest needs a running backend and DATABASE_URL.
const test = require('node:test');
const assert = require('node:assert');
const { board, call, player, sql } = require('./support');
const { MAX_PROPOSALS, proposalsFor } = require('../dist/board/board.rules');
const { cityDay } = require('../dist/common/city-day');
const { eligibilityOf } = require('../dist/errands/errands');
const { errandsFor } = require('../dist/errands/errands.rules');

const skip = !process.env.DATABASE_URL;
const pay = { garbage: 100, bus: 90, truck: 110 };
const texts = (s) => proposalsFor(s).map((p) => p.text);

test('proposals say how far they are and about what they pay', () => {
  const list = proposalsFor({ pay, open: new Set(), at: { x: 1630, y: -2325, z: 13.5 } });
  const centre = list.find((p) => p.place === 'Central de trabajo');
  assert.ok(centre.metres < 15, 'standing at the centre');
  assert.equal(centre.pay, 100);
  assert.ok(list.every((p) => p.pay > 0 && p.metres > 0), 'every one has a distance and a pay');
  assert.ok(proposalsFor({ pay, open: new Set() }).every((p) => p.metres === 0), 'unknown position');
});

test('what a pending errand asks for comes first, and says why', () => {
  assert.deepEqual(texts({ pay, open: new Set() }), [
    'Haz una ruta de basura', 'Pesca en el muelle', 'Conduce un autobús', 'Haz un viaje de camión',
  ]);
  const list = proposalsFor({ pay, open: new Set(['truck']) });
  assert.ok(list.length <= MAX_PROPOSALS);
  assert.equal(list[0].text, 'Haz un viaje de camión');
  assert.deepEqual(list.map((p) => p.reason), ['de un encargo', '', '', '']);
  const rain = proposalsFor({ pay, open: new Set(), raining: true });
  assert.equal(rain.find((p) => p.place === 'Muelle de pesca').reason, 'con lluvia pican más');
});

test('the board shows level, missions with their progress and real proposals', { skip }, async () => {
  const me = await player();
  await sql('DELETE FROM errand_days WHERE character_id = $1', [me.characterId]);
  const empty = await call(board, 'Get', me);
  assert.equal(empty.status, 1);
  assert.equal(empty.level, 1);
  assert.equal(empty.xpToNext, 100);
  assert.equal(empty.errands.length, 3);
  // What is possible right now counts: without rain ahead, nobody is asked to fish in the rain.
  const can = await eligibilityOf({ query: (t, p) => sql(t, p).then((rows) => ({ rows })) }, me.characterId);
  assert.deepEqual(
    empty.errands.map((m) => m.title),
    errandsFor(me.characterId, cityDay(), 1, can).map((e) => e.title),
  );
  assert.ok(empty.errands.every((m) => m.percent === 0 && !m.paid));
  assert.ok(empty.proposals.length > 0 && empty.proposals.length <= MAX_PROPOSALS);

  await sql('UPDATE characters SET xp = 150 WHERE id = $1', [me.characterId]);
  const later = await call(board, 'Get', me);
  assert.equal(later.level, 2);
  assert.equal(later.xpToNext, 150);
});

test('the board is only for the owner of the character', { skip }, async () => {
  const me = await player();
  const other = await player();
  assert.equal((await call(board, 'Get', { ...other, characterId: me.characterId })).status, 5);
});
