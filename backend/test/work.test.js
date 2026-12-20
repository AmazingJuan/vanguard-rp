// Rules need nothing; the rest needs a running backend and DATABASE_URL.
const test = require('node:test');
const assert = require('node:assert');
const { auth, work, economy, call, player, sql, workOnce } = require('./support');
const { DEPOT } = require('../dist/jobs/job.rules');
const W = require('../dist/work/work.rules');

const skip = !process.env.DATABASE_URL;
const start = (who, kind = 'garbage') => call(work, 'Start', { ...who, at: DEPOT, kind });
const join = (who, run) => call(work, 'Join', { ...who, at: DEPOT, run: run.id });
const arrive = (who, run, more = {}) => call(work, 'Arrive', { ...who, at: run.position, run: run.id, stop: run.stop, ...more });
const ready = (run) => sql('UPDATE work_runs SET not_before = NOW() WHERE id = $1', [run.id]);
const cash = async (who) => Number((await call(economy, 'GetBalance', who)).cash);

test('a route is the same for the same seed, visits each stop once, has its size and ends at the centre', () => {
  for (const kind of ['garbage', 'bus']) {
    const route = W.routeFor(kind, 'a');
    assert.deepEqual(W.routeFor(kind, 'a'), route);
    assert.equal(route.length, W.JOBS[kind].stops + 1);
    assert.deepEqual(route.at(-1), W.HOME);
    assert.equal(new Set(route.map((s) => s.name)).size, route.length);
    assert.equal(W.routeFor(kind, 'a', true).length, W.STARTER_STOPS + 1);
  }
  assert.ok(new Set(Array.from({ length: 30 }, (_, i) => W.routeFor('bus', `s${i}`)[0].name)).size > 1, 'they differ');
  const trip = W.routeFor('truck', 'a');
  assert.equal(trip.length, 2);
  assert.equal(trip[1].name, W.HOME.name, 'the truck comes back');
});

test('every job is worth the same per hour, whatever the route', () => {
  for (const kind of W.KINDS) {
    for (let i = 0; i < 20; i++) {
      const route = W.routeFor(kind, `r${i}`);
      const hourly = (W.payFor(kind, route) * 3600) / W.secondsFor(kind, route);
      assert.ok(Math.abs(hourly - W.HOURLY_PAY) < W.HOURLY_PAY * 0.05, `${kind}: ${hourly}`);
      assert.ok(W.secondsFor(kind, route) < W.RUN_MINUTES * 60);
    }
  }
});

test('company adds a quarter, and only for the stops one was at', () => {
  assert.equal(W.shareOf(100, 10, 0, 10), 100);
  assert.equal(W.shareOf(100, 10, 10, 10), 125);
  assert.equal(W.shareOf(100, 5, 0, 10), 50);
  assert.equal(W.shareOf(100, 5, 5, 10), 63);
  assert.equal(W.tookPart(5, 10), true);
  assert.equal(W.tookPart(4, 10), false);
  assert.equal(W.detailOf('garbage', W.routeFor('garbage', 'a')), '10 contenedores');
});

test('what is shown is what one gets, and giving up does not bring a better one', { skip }, async () => {
  const me = await player();
  assert.equal((await call(work, 'List', { ...me, at: { x: 0, y: 0, z: 0 } })).status, 6, 'only at the centre');
  const { offers, crewPercent } = await call(work, 'List', { ...me, at: DEPOT });
  assert.deepEqual(offers.map((o) => o.name), ['Basurero', 'Autobús', 'Camionero']);
  assert.equal(crewPercent, 25);
  const first = await start(me);
  assert.equal(first.status, 1);
  assert.equal(first.run.stops, W.STARTER_STOPS + 1, 'the first one is short');
  assert.equal(Number(first.run.pay), Number(offers[0].pay));
  assert.equal((await call(work, 'Current', me)).run.destination, first.run.destination);
  assert.equal((await call(work, 'Leave', me)).status, 1);
  assert.equal((await call(work, 'Current', me)).status, 5);
  assert.equal((await sql('SELECT 1 FROM work_runs WHERE id = $1', [first.run.id])).length, 0, 'an empty crew leaves nothing');
  assert.equal((await start(me)).run.destination, first.run.destination);
  assert.equal((await start(await player(), 'pirata')).status, 5);
});

test('a stop needs being there, the time it takes, and counts once', { skip }, async () => {
  const me = await player();
  const { run } = await start(me);
  assert.equal((await arrive(me, run)).status, 6, 'too fast');
  await ready(run);
  assert.equal((await arrive(me, { ...run, position: { x: 0, y: 0, z: 0 } })).status, 6, 'not there');
  assert.equal((await arrive(await player(), run)).status, 5, 'not theirs');
  const both = await Promise.all([arrive(me, run), arrive(me, run)]);
  assert.deepEqual(both.map((r) => r.status).sort(), [1, 3]);
  const next = both.find((r) => r.status === 1);
  assert.equal(next.finished, false);
  assert.equal(next.run.stop, 1);
  assert.equal(await cash(me), 500, 'nothing is paid halfway');
});

test('alone it pays what it said, once, and leaves a fact', { skip }, async () => {
  const me = await player();
  const { offers } = await call(work, 'List', { ...me, at: DEPOT });
  const done = await workOnce(me, 'truck');
  assert.equal(done.payments.length, 1);
  assert.equal(Number(done.mine.paid), Number(offers.find((o) => o.kind === 'truck').pay));
  assert.equal(await cash(me), 500 + Number(done.mine.paid));
  assert.equal(Number(done.mine.cash), await cash(me));
  assert.deepEqual((await sql('SELECT kind, amount FROM facts WHERE character_id = $1', [me.characterId])), [{ kind: 'truck', amount: 1 }]);
  assert.equal((await call(work, 'Current', me)).status, 5);
  assert.equal((await start(me)).run.stops, W.JOBS.garbage.stops + 1, 'the next ones are whole');
});

test('a crew earns a quarter more each, only for the stops they were at', { skip }, async () => {
  const [leader, mate, late, fourth] = [await player(), await player(), await player(), await player()];
  const { run } = await start(leader);
  assert.equal((await call(work, 'Join', { ...mate, at: { x: 0, y: 0, z: 0 }, run: run.id })).status, 6, 'from far away');
  assert.equal((await join(mate, run)).status, 1);
  assert.equal((await join(late, run)).status, 1);
  assert.equal((await join(fourth, run)).status, 6, 'full');
  assert.equal((await join(mate, run)).status, 3);

  let at = run;
  let last;
  for (let i = 0; i < run.stops; i++) {
    await ready(at);
    // The mate is always there; the late one, only at the first stop. A stranger is ignored.
    const present = [mate.characterId, fourth.characterId, ...(i === 0 ? [late.characterId] : [])];
    last = await arrive(i % 2 ? mate : leader, at, { present: i % 2 ? [leader.characterId] : present });
    assert.equal(last.status, 1, last.message);
    at = last.run;
  }
  assert.equal(last.finished, true);
  const paid = new Map(last.payments.map((p) => [p.characterId, Number(p.paid)]));
  const pay = Number(run.pay);
  assert.equal(paid.get(leader.characterId), W.shareOf(pay, run.stops, run.stops, run.stops));
  assert.equal(paid.get(mate.characterId), W.shareOf(pay, run.stops, run.stops, run.stops));
  assert.equal(paid.get(late.characterId), W.shareOf(pay, 1, 1, run.stops));
  assert.equal(paid.has(fourth.characterId), false);
  for (const who of [leader, mate, late]) assert.equal(await cash(who), 500 + paid.get(who.characterId));
  assert.equal((await sql('SELECT 1 FROM facts WHERE character_id = $1', [late.characterId])).length, 0, 'one stop is not a route');
});

test('a crew that left takes nobody else, and goes on when one gives up', { skip }, async () => {
  const [leader, mate] = [await player(), await player()];
  const { run } = await start(leader);
  await join(mate, run);
  await ready(run);
  const { run: second } = await arrive(leader, run, { present: [mate.characterId] });
  assert.equal((await join(await player(), run)).status, 6, 'already on its way');
  await call(work, 'Leave', leader);
  assert.equal((await arrive(leader, second)).status, 5);
  await ready(second);
  assert.equal((await arrive(mate, second)).status, 1, 'the other one carries on');
});

test('two of the crew finishing at once are paid once', { skip }, async () => {
  const [leader, mate] = [await player(), await player()];
  const { run } = await start(leader, 'truck');
  await join(mate, run);
  await ready(run);
  const { run: last } = await arrive(leader, run, { present: [mate.characterId] });
  await ready(last);
  const both = await Promise.all([arrive(leader, last, { present: [mate.characterId] }), arrive(mate, last, { present: [leader.characterId] })]);
  assert.equal(both.filter((r) => r.status === 1).length, 1);
  const paid = W.shareOf(Number(run.pay), 2, 2, 2);
  assert.equal(await cash(leader), 500 + paid);
  assert.equal(await cash(mate), 500 + paid);
});

test('a forgotten route is over and does not keep anyone', { skip }, async () => {
  const me = await player();
  const { run } = await start(me);
  await sql("UPDATE work_runs SET last_at = NOW() - INTERVAL '2 hours', not_before = NOW() WHERE id = $1", [run.id]);
  assert.equal((await call(work, 'Current', me)).status, 5);
  assert.equal((await arrive(me, run)).status, 5);
  assert.equal((await start(me, 'bus')).status, 1);
});

test('the last stop is handing the vehicle back, without getting off', { skip }, async () => {
  const me = await player();
  let { run } = await start(me);
  assert.equal(run.onFoot, true);
  while (!run.returning) {
    await ready(run);
    ({ run } = await arrive(me, run));
  }
  assert.equal(run.stop, run.stops - 1);
  assert.equal(run.onFoot, false);
  assert.equal(await cash(me), 500, 'not paid until it is back');
  await ready(run);
  assert.equal((await arrive(me, run)).finished, true);
});

test('a route left behind never blocks the next one', { skip }, async () => {
  const [me, mate] = [await player(), await player()];
  const { run: old } = await start(me);
  const { run } = await start(me, 'bus');
  assert.equal(run.kind, 'bus');
  assert.equal((await sql('SELECT 1 FROM work_runs WHERE id = $1', [old.id])).length, 0);
  await call(work, 'Leave', { ...me, run: old.id });
  assert.equal((await call(work, 'Current', me)).run.id, run.id, 'leaving the old one, late, does not touch the new one');
  await start(mate);
  assert.equal((await join(mate, run)).status, 1);
});

test('leaving the server leaves the job, and the crew goes on', { skip }, async () => {
  const [leader, mate] = [await player(), await player()];
  const { run } = await start(leader, 'truck');
  await join(mate, run);
  await ready(run);
  const { run: last } = await arrive(leader, run, { present: [mate.characterId] });
  await call(auth, 'Logout', { accountId: leader.accountId, sessionToken: 'otra' });
  assert.equal((await call(work, 'Current', leader)).status, 1, 'only with their own session');
  await call(auth, 'Logout', leader);
  await ready(last);
  const done = await arrive(mate, last);
  assert.equal(done.finished, true);
  assert.deepEqual(done.payments.map((p) => p.characterId), [mate.characterId], 'whoever left is not paid');
});
