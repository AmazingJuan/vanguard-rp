// Rules need nothing; the rest needs a running backend and DATABASE_URL.
const test = require('node:test');
const assert = require('node:assert');
const { board, call, player, sql } = require('./support');
const G = require('../dist/goals/goals.rules');
const { cityDay } = require('../dist/common/city-day');

const skip = !process.env.DATABASE_URL;

test('weeks start on Monday and say how many days are left', () => {
  assert.equal(G.weekOf('2026-03-02'), '2026-03-02');
  assert.equal(G.weekOf('2026-03-04'), '2026-03-02');
  assert.equal(G.weekOf('2026-03-08'), '2026-03-02');
  assert.equal(G.weekOf('2026-03-09'), '2026-03-09');
  assert.equal(G.daysLeft('2026-03-02'), 7);
  assert.equal(G.daysLeft('2026-03-08'), 1);
});

test('a goal under way when the old jobs went away is about the new ones', () => {
  for (const id of ['streets', 'wheels', 'fish']) assert.ok(G.GOALS.some((g) => g.id === id), id);
});

test('the goal rotates by week and its target follows last week, within limits', () => {
  const ids = ['2026-03-02', '2026-03-09', '2026-03-16', '2026-03-23'].map((w) => G.goalOfWeek(w).id);
  assert.equal(new Set(ids.slice(0, 3)).size, 3, 'three different ones in a row');
  assert.equal(ids[0], ids[3]);
  const goal = G.GOALS[0];
  assert.equal(G.targetFor(goal, 0), goal.min);
  assert.equal(G.targetFor(goal, 5), 5 * goal.perPlayer);
  assert.equal(G.targetFor(goal, 10_000), goal.max);
});

test('only whoever helped enough is paid, only once and only when the city arrives', () => {
  const goal = G.GOALS[1];
  assert.equal(G.canClaim(goal, 10, 10, goal.minimum, false), true);
  assert.equal(G.canClaim(goal, 9, 10, goal.minimum, false), false, 'the city has not arrived');
  assert.equal(G.canClaim(goal, 50, 10, goal.minimum - 1, false), false, 'too little of their own');
  assert.equal(G.canClaim(goal, 50, 10, 50, true), false, 'already paid');
  assert.equal(G.worth(G.GOALS[0], [{ kind: 'garbage', amount: 3 }, { kind: 'garbage', amount: '2' }, { kind: 'fish', amount: 9 }]), 5);
});

const week = G.weekOf(cityDay());
const fix = (kind, target) =>
  sql(
    `INSERT INTO city_goals (week, kind, target) VALUES ($1, $2, $3)
     ON CONFLICT (week) DO UPDATE SET kind = EXCLUDED.kind, target = EXCLUDED.target`,
    [week, kind, target],
  );
const deliver = (who, n) =>
  sql("INSERT INTO facts (character_id, kind, amount) VALUES ($1, 'bus', $2)", [who.characterId, n]);

test('the week gets a goal the first time it is needed and its target stays fixed', { skip }, async () => {
  await sql('DELETE FROM goal_claims WHERE week = $1', [week]);
  await sql('DELETE FROM city_goals WHERE week = $1', [week]);
  const me = await player();
  const first = (await call(board, 'Get', me)).goal;
  assert.ok(first.target > 0 && first.title);
  await deliver(me, 50);
  for (let i = 0; i < 3; i++) await deliver(await player(), 40);
  const later = (await call(board, 'Get', me)).goal;
  assert.equal(later.target, first.target, 'moving facts cannot move the target');
  const [row] = await sql('SELECT target FROM city_goals WHERE week = $1', [week]);
  assert.equal(row.target, first.target);
});

test('the goal pays once per person, only to who contributed, under concurrency', { skip }, async () => {
  await fix('wheels', 1);
  const worker = await player();
  const idler = await player();
  const before = await call(board, 'ClaimGoal', worker);
  assert.notEqual(before.status, 1, 'nothing brought, nothing paid');
  await deliver(worker, 3);
  const view = (await call(board, 'Get', worker)).goal;
  assert.equal(view.title, 'La ciudad en marcha');
  assert.ok(view.canClaim && view.mine >= 3 && view.city >= view.target);

  const tries = await Promise.all([1, 2, 3].map(() => call(board, 'ClaimGoal', worker)));
  assert.equal(tries.filter((t) => t.status === 1).length, 1, 'one payment');
  const paid = tries.find((t) => t.status === 1);
  assert.equal(Number(paid.cash), 500 + G.GOAL_PAY);
  assert.equal(paid.progress.notes[0].title, 'Meta de la semana');
  assert.equal((await sql("SELECT 1 FROM money_movements WHERE to_character_id = $1 AND reason = 'goal'", [worker.characterId])).length, 1);
  assert.equal((await call(board, 'Get', worker)).goal.claimed, true);

  const denied = await call(board, 'ClaimGoal', idler);
  assert.notEqual(denied.status, 1, 'the city arrived but this person brought nothing');
  assert.match(denied.message, /aportar/);
});
