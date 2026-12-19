// Rules need nothing; the rest needs a running backend and DATABASE_URL.
const test = require('node:test');
const assert = require('node:assert');
const { board, call, errands, player, sql } = require('./support');
const N = require('../dist/neighbours/neighbours.rules');
const { cityDay } = require('../dist/common/city-day');

const skip = !process.env.DATABASE_URL;
const at = (n) => ({ ...n.position });
const moment = (over = {}) => ({ hour: 10, night: false, weather: 'clear', helped: 0, seed: 's', ...over });

test('five people, each with a place, a face, a pose and distinct positions', () => {
  assert.equal(N.NEIGHBOURS.length, 5);
  assert.equal(new Set(N.NEIGHBOURS.map((n) => n.id)).size, 5);
  assert.equal(new Set(N.NEIGHBOURS.map((n) => n.name)).size, 5);
  const [a, ...rest] = N.NEIGHBOURS;
  for (const b of rest) assert.ok(Math.hypot(a.position.x - b.position.x, a.position.y - b.position.y) > 1);
  for (const n of N.NEIGHBOURS) assert.ok(n.pose.library && n.pose.name && n.skin > 0);
});

test('every line is short enough for the chat and nobody repeats another', () => {
  const seen = new Map();
  for (const n of N.NEIGHBOURS) {
    const lines = N.allGreetings(n.id);
    assert.ok(lines.length >= 15, n.id);
    for (const line of lines) {
      assert.ok(line.length <= 110, `${n.id}: "${line}" is ${line.length}`);
      assert.ok(!seen.has(line), `"${line}" repeats ${seen.get(line)}`);
      seen.set(line, n.id);
      assert.ok(!/\b(bienvenid[oa]|querid[oa]|amig[oa]|señor|señora)\b/i.test(line), `${n.id}: gendered "${line}"`);
    }
  }
});

test('greetings change with the hour, the weather and the history', () => {
  const sets = (over) => new Set(N.NEIGHBOURS.flatMap((n) => N.greetings(n.id, moment(over))));
  assert.notDeepEqual([...sets({ hour: 8 })], [...sets({ hour: 23, night: true })]);
  assert.notDeepEqual([...sets({})], [...sets({ weather: 'rain' })]);
  assert.notDeepEqual([...sets({})], [...sets({ helped: 12 })]);
  assert.ok(N.greetings('marta', moment({ weather: 'rain' })).length > N.greetings('marta', moment()).length);
  assert.deepEqual(N.greetings('chucho', moment()), N.greetings('chucho', moment()), 'the same moment, the same words');
  const variety = new Set(Array.from({ length: 30 }, (_, i) => N.greetings('aurelio', moment({ seed: `x${i}`, helped: 3 })).join('|')));
  assert.ok(variety.size >= 3, 'not always the same');
});

test('the backend says who is where, and they can be spoken to only up close', { skip }, async () => {
  const me = await player();
  const list = await call(board, 'Neighbours', me);
  assert.equal(list.status, 1);
  assert.equal(list.neighbours.length, 5);
  assert.ok(list.reach > 0);

  const marta = N.neighbourOf('marta');
  const far = await call(board, 'Talk', { ...me, neighbour: 'marta', at: { x: 0, y: 0, z: 0 } });
  assert.notEqual(far.status, 1);
  const nobody = await call(board, 'Talk', { ...me, neighbour: 'nadie', at: at(marta) });
  assert.notEqual(nobody.status, 1);
  const near = await call(board, 'Talk', { ...me, neighbour: 'marta', at: at(marta) });
  assert.equal(near.status, 1);
  assert.equal(near.name, 'Doña Marta');
  assert.ok(near.lines.length >= 2 && near.lines.every((l) => l.length > 0));
});

test('they ask for the errand, follow it up and thank for it', { skip }, async () => {
  const me = await errands(await player(), ['chucho_tres']);
  const chucho = N.neighbourOf('chucho');
  const ask = await call(board, 'Talk', { ...me, neighbour: 'chucho', at: at(chucho) });
  assert.ok(ask.errandLines.includes(require('../dist/errands/errands.rules').errandOf('chucho_tres').asks));
  assert.equal(ask.skin, 29);
  assert.equal(ask.errand.title, 'Tres direcciones');
  assert.equal(Number(ask.errand.pay), 130);
  assert.equal(ask.markName, 'Central de reparto');
  assert.ok(ask.mark.x !== 0);

  await sql("INSERT INTO facts (character_id, kind, amount) VALUES ($1, 'delivery', 1)", [me.characterId]);
  const going = await call(board, 'Talk', { ...me, neighbour: 'chucho', at: at(chucho) });
  assert.ok(going.errandLines.some((l) => /Reparte 3 paquetes/i.test(l)), 'speaks of what is left');

  const other = await call(board, 'Talk', { ...me, neighbour: 'ivan', at: at(N.neighbourOf('ivan')) });
  assert.ok(other.errandLines.some((l) => /Hoy no tengo nada/.test(l)));

  await sql("INSERT INTO errand_claims (character_id, day, errand, paid) VALUES ($1, $2, 'chucho_tres', 130)", [me.characterId, cityDay()]);
  const done = await call(board, 'Talk', { ...me, neighbour: 'chucho', at: at(chucho) });
  assert.ok(done.errandLines.includes(require('../dist/errands/errands.rules').errandOf('chucho_tres').thanks));
  assert.equal(done.markName, '');
});

test('the board carries the cards, the clock and the goal', { skip }, async () => {
  const me = await player();
  await sql('DELETE FROM errand_days WHERE character_id = $1', [me.characterId]);
  const view = await call(board, 'Get', me);
  assert.equal(view.errands.length, 3);
  for (const card of view.errands) {
    assert.ok(card.neighbour && card.title && card.skin > 0 && card.steps >= 1);
    assert.ok(card.step.length > 0 && card.pay >= 60 && !card.paid && card.percent === 0);
  }
  assert.match(view.clock, /^\d\d:\d\d$/);
  assert.ok(['Despejado', 'Nublado', 'Lluvia', 'Niebla'].includes(view.weather));
  assert.ok(view.goal.title && view.goal.target > 0 && view.goal.daysLeft >= 1);
  assert.equal(view.xpPercent, 0);
  assert.equal(view.title, '');
});
