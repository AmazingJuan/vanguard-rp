// Rules need nothing; the rest needs a running backend and DATABASE_URL.
const test = require('node:test');
const assert = require('node:assert');
const { jobs, economy, call, player, sql } = require('./support');
const D = require('../dist/jobs/delivery.rules');
const { DEPOT, DESTINATIONS, firstDestination, distance } = require('../dist/jobs/job.rules');

const skip = !process.env.DATABASE_URL;
const at = (who, method, position, more = {}) => call(jobs, method, { ...who, at: position, ...more });
const cash = async (who) => Number((await call(economy, 'GetBalance', who)).cash);
const id = '9a1c3f7e-2b44-4c1e-8d21-0a5b6c7d8e9f';

test('the offers are the same for the same person and slot, and always include a normal parcel', () => {
  for (let slot = 100; slot < 160; slot++) {
    const a = D.offersFor(id, slot, 4, 2);
    assert.deepEqual(a, D.offersFor(id, slot, 4, 2), 'asking again cannot reroll');
    assert.equal(a.length, 3);
    assert.ok(a.some((o) => o.kind === 'normal'));
    assert.ok(a.every((o) => o.pay > 0 && o.metres > 0 && o.stops.length === (o.kind === 'route' ? 3 : 1)));
    for (const o of a.filter((x) => x.kind === 'route')) assert.equal(new Set(o.stops.map((s) => s.name)).size, 3);
  }
  const seen = new Set();
  for (let slot = 0; slot < 200; slot++) seen.add(D.offersFor(id, slot, 4, 2).map((o) => o.kind + o.stops[0].name).join());
  assert.ok(seen.size > 100, 'they change every five minutes');
  const other = D.offersFor('0b1c3f7e-2b44-4c1e-8d21-0a5b6c7d8e9f', 120, 4, 2);
  assert.notDeepEqual(other, D.offersFor(id, 120, 4, 2), 'each person has their own');
});

test('the kinds open with the level: urgent at 2, fragile at 3 and a route of three stops at 4', () => {
  const kindsSeen = (level) => {
    const kinds = new Set();
    for (let slot = 0; slot < 300; slot++) D.offersFor(id, slot, level, 1).forEach((o) => kinds.add(o.kind));
    return [...kinds].sort();
  };
  assert.deepEqual(kindsSeen(1), ['normal']);
  assert.deepEqual(kindsSeen(2), ['normal', 'urgent']);
  assert.deepEqual(kindsSeen(3), ['fragile', 'normal', 'urgent']);
  assert.deepEqual(kindsSeen(4), ['fragile', 'normal', 'route', 'urgent']);
  assert.deepEqual(D.kindsAt(7), ['normal', 'urgent', 'fragile', 'route']);
  assert.equal(D.slotIsValid(D.slotOf()), true);
  assert.equal(D.slotIsValid(D.slotOf() - 2), false);
});

test('a tip is separate, small and never above 40 % of the pay', () => {
  const base = { pay: 100, seconds: 1, metres: 800, condition: 100, weather: 'rain' };
  assert.equal(D.tipFor(base), 15, 'speed, condition and weather together are the most: 15 %');
  assert.equal(D.tipFor({ ...base, seconds: 99999, condition: 0, weather: 'clear' }), 0);
  assert.ok(D.tipFor({ ...base, seconds: 70 }) > D.tipFor({ ...base, seconds: 150 }), 'quicker tips more');
  assert.ok(D.tipFor({ ...base, condition: 90 }) > D.tipFor({ ...base, condition: 60 }), 'a better parcel tips more');
  assert.ok(D.tipFor(base) > D.tipFor({ ...base, weather: 'clear' }), 'bad weather tips more');
  for (const pay of [1, 50, 1000]) assert.ok(D.tipFor({ ...base, pay }) <= pay * D.TIP_CAP);
  assert.equal(D.TIP_CAP, 0.4);
});

test('a parcel can only get worse, and a bad one pays less', () => {
  assert.equal(D.conditionAfter(100, 70), 70);
  assert.equal(D.conditionAfter(70, 100), 70, 'an improvement is not believed');
  assert.equal(D.conditionAfter(70, -5), 0);
  assert.equal(D.conditionAfter(70, NaN), 0);
  assert.equal(D.conditionAfter(100, 999), 100);
  assert.equal(D.conditionFactor(39), 0.7);
  assert.equal(D.conditionFactor(40), 1);
});

test('the rush falls with the clock and is at most a tenth of the pay', () => {
  assert.equal(D.rushNow(100, 100, 100), 10);
  assert.equal(D.rushNow(100, 50, 100), 5);
  assert.equal(D.rushNow(100, 0, 100), 0);
  assert.equal(D.rushNow(100, -5, 100), 0);
  assert.equal(D.rushNow(100, 500, 100), 10, 'never above the maximum');
  assert.ok(D.rushSeconds(1000) > 100);
});

test('what the person at the door says depends on the parcel, the hour and the weather, with variety', () => {
  for (const feel of ['good', 'ok', 'bad']) assert.ok(D.PHRASES.BY_CONDITION[feel].length >= 4, feel);
  for (const k of ['fast', 'slow']) assert.ok(D.PHRASES.BY_SPEED[k].length >= 4, k);
  for (const k of ['rain', 'fog']) assert.ok(D.PHRASES.BY_WEATHER[k].length >= 4, k);
  const all = Object.values(D.PHRASES).flatMap((g) => Object.values(g).flat());
  assert.equal(new Set(all).size, all.length, 'no line repeats another');
  for (const line of all) {
    assert.ok(line.length <= 100, line);
    assert.ok(!/\b(querid[oa]|amig[oa]|señor|señora|joven)\b/i.test(line), `gendered: ${line}`);
  }
  const base = { condition: 95, seconds: 40, metres: 500, weather: 'clear', seed: 'a' };
  assert.equal(D.phraseFor(base), D.phraseFor(base), 'the same delivery, the same words');
  assert.notEqual(D.phraseFor(base), D.phraseFor({ ...base, condition: 20 }));
  assert.notEqual(D.phraseFor(base), D.phraseFor({ ...base, seconds: 900 }));
  assert.notEqual(D.phraseFor(base), D.phraseFor({ ...base, weather: 'rain' }));
  const variety = new Set(Array.from({ length: 40 }, (_, i) => D.phraseFor({ ...base, seed: `s${i}` })));
  assert.ok(variety.size >= 5);
  assert.equal(D.feelOf(80), 'good');
  assert.equal(D.feelOf(79), 'ok');
  assert.equal(D.feelOf(49), 'bad');
});

// --- The backend ---

const skill = async (who, level, completed) => {
  await sql('UPDATE characters SET xp = $2 WHERE id = $1', [who.characterId, 50 * level * (level - 1)]);
  if (completed) {
    await sql("INSERT INTO job_progress (character_id, job, completed) VALUES ($1, 'delivery', $2) ON CONFLICT (character_id, job) DO UPDATE SET completed = $2", [who.characterId, completed]);
  }
  return who;
};
const arrive = async (who, order) => {
  await sql('UPDATE deliveries SET not_before = NOW() WHERE character_id = $1', [who.characterId]);
  return order.position;
};

test('someone new gets a plain parcel to the nearest address, with no choice', { skip }, async () => {
  const me = await player();
  const offers = await at(me, 'Offers', DEPOT);
  assert.equal(offers.status, 1);
  assert.equal(offers.simple, true);
  assert.equal(offers.offers.length, 0);
  const order = await at(me, 'StartDelivery', DEPOT, { offer: 2 });
  assert.equal(order.kind, 'normal');
  assert.equal(order.destination, firstDestination().name);
  assert.equal((await at(me, 'Offers', { x: 0, y: 0, z: 0 })).status, 6, 'only at the depot');
});

test('the same three offers come back, and choosing one starts that parcel', { skip }, async () => {
  const me = await skill(await player(), 4, 6);
  const first = await at(me, 'Offers', DEPOT);
  const again = await at(me, 'Offers', DEPOT);
  assert.equal(first.offers.length, 3);
  assert.deepEqual(again.offers, first.offers);
  assert.ok(first.secondsLeft > 0 && first.secondsLeft <= 300);
  const wanted = first.offers.findIndex((o) => o.kind !== 'normal') + 1 || 1;
  const picked = first.offers[wanted - 1];
  const order = await at(me, 'StartDelivery', DEPOT, { offer: wanted, slot: first.slot });
  assert.equal(order.status, 1, order.message);
  assert.equal(order.kind, picked.kind);
  assert.equal(order.destination, picked.destination);
  assert.equal(Number(order.pay), Number(picked.pay));
  assert.equal(order.legs, picked.stops.length);
  assert.equal(order.leg, 1);
  assert.equal(order.condition, 100);
  await at(me, 'CancelDelivery', DEPOT);
  assert.equal((await at(me, 'StartDelivery', DEPOT, { offer: 9, slot: first.slot })).status, 6, 'no such offer');
  assert.equal((await at(me, 'StartDelivery', DEPOT, { offer: 1, slot: first.slot - 5 })).status, 6, 'old offers');
});

test('an urgent parcel counts down and pays its extra only while there is time', { skip }, async () => {
  const me = await skill(await player(), 2, 3);
  const order = await at(me, 'StartDelivery', DEPOT, { offer: 0 });
  await sql("UPDATE deliveries SET kind = 'urgent', rush_until = NOW() + INTERVAL '100 seconds', rush_seconds = 100, order_started_at = NOW() - INTERVAL '30 seconds', pay = 200 WHERE character_id = $1", [me.characterId]);
  const now = await at(me, 'CurrentDelivery', DEPOT);
  assert.equal(now.kind, 'urgent');
  assert.ok(now.rushSecondsLeft > 90 && now.rushSecondsLeft <= 100);
  assert.ok(Number(now.rush) > 15 && Number(now.rush) <= 20, 'a tenth of 200 at most');
  const done = await at(me, 'FinishDelivery', await arrive(me, order), { condition: 100 });
  assert.equal(done.status, 1);
  assert.ok(Number(done.rush) > 15 && Number(done.rush) <= 20);
  assert.equal(Number(done.paid), 200 + Number(done.rush) + Number(done.tip));
  assert.equal(await cash(me), 500 + Number(done.paid));

  const late = await skill(await player(), 2, 3);
  const slow = await at(late, 'StartDelivery', DEPOT, { offer: 0 });
  await sql("UPDATE deliveries SET kind = 'urgent', rush_until = NOW() - INTERVAL '5 seconds', rush_seconds = 100, pay = 200 WHERE character_id = $1", [late.characterId]);
  const paid = await at(late, 'FinishDelivery', await arrive(late, slow));
  assert.equal(Number(paid.rush), 0);
});

test('a fragile parcel only gets worse, pays less when wrecked and a better one tips', { skip }, async () => {
  const me = await skill(await player(), 3, 3);
  const order = await at(me, 'StartDelivery', DEPOT, { offer: 0 });
  await sql("UPDATE deliveries SET kind = 'fragile', pay = 100 WHERE character_id = $1", [me.characterId]);
  assert.equal((await at(me, 'ReportCondition', DEPOT, { condition: 70 })).condition, 70);
  assert.equal((await at(me, 'ReportCondition', DEPOT, { condition: 100 })).condition, 70, 'it does not mend');
  assert.equal((await at(me, 'ReportCondition', DEPOT, { condition: 30 })).condition, 30);
  const done = await at(me, 'FinishDelivery', await arrive(me, order), { condition: 100 });
  assert.equal(done.condition, 30, 'what the game says after cannot improve it');
  assert.equal(Number(done.paid) - Number(done.tip) - Number(done.rush), 70, 'a wreck pays 70 %');
  assert.match(done.phrase, /\S/);
  assert.ok(Number(done.tip) <= 100 * 0.4);

  const careful = await skill(await player(), 3, 3);
  const nice = await at(careful, 'StartDelivery', DEPOT, { offer: 0 });
  await sql("UPDATE deliveries SET kind = 'fragile', pay = 100 WHERE character_id = $1", [careful.characterId]);
  const fine = await at(careful, 'FinishDelivery', await arrive(careful, nice), { condition: 100 });
  assert.ok(Number(fine.tip) > Number(done.tip));
  assert.ok(Number(fine.paid) >= 100);
});

test('a route takes three stops and pays only at the last', { skip }, async () => {
  const me = await skill(await player(), 4, 6);
  await at(me, 'StartDelivery', DEPOT, { offer: 0 });
  const a = DESTINATIONS[0], b = DESTINATIONS[1], c = DESTINATIONS[2];
  const rest = JSON.stringify([{ name: b.name, x: b.x, y: b.y, z: b.z }, { name: c.name, x: c.x, y: c.y, z: c.z }]);
  await sql("UPDATE deliveries SET kind = 'route', legs = 3, leg = 1, destination = $2, x = $3, y = $4, z = $5, stops = $6::jsonb, pay = 150 WHERE character_id = $1",
    [me.characterId, a.name, a.x, a.y, a.z, rest]);
  const go = async (place) => {
    await sql('UPDATE deliveries SET not_before = NOW() WHERE character_id = $1', [me.characterId]);
    return at(me, 'FinishDelivery', place, { condition: 100 });
  };
  const one = await go(a);
  assert.equal(one.more, true);
  assert.equal(one.destination, b.name);
  assert.equal(Number(one.paid), 0);
  assert.equal(await cash(me), 500);
  const state = await at(me, 'CurrentDelivery', DEPOT);
  assert.equal(state.leg, 2);
  assert.equal(state.legs, 3);
  assert.equal((await at(me, 'FinishDelivery', a, { condition: 100 })).status, 6, 'the wrong stop');
  const two = await go(b);
  assert.equal(two.more, true);
  const three = await go(c);
  assert.equal(three.status, 1);
  assert.ok(!three.more);
  assert.ok(Number(three.paid) >= 150);
  assert.equal(await cash(me), 500 + Number(three.paid));
});

test('a parcel on its way when the update came still works', { skip }, async () => {
  const me = await player();
  const to = DESTINATIONS[0];
  // An old row: only the columns it had before kinds and stops.
  await sql(
    `INSERT INTO deliveries (character_id, destination, x, y, z, pay, not_before) VALUES ($1, $2, $3, $4, $5, 77, NOW())`,
    [me.characterId, to.name, to.x, to.y, to.z],
  );
  const now = await at(me, 'CurrentDelivery', DEPOT);
  assert.equal(now.kind, 'normal');
  assert.equal(now.legs, 1);
  assert.equal(Number(now.pay), 77);
  const done = await at(me, 'FinishDelivery', { x: to.x, y: to.y, z: to.z });
  assert.equal(done.status, 1);
  assert.ok(Number(done.paid) >= 77);
  const freight = await sql('SELECT condition FROM freights LIMIT 1');
  assert.ok(freight.every((f) => f.condition >= 0));
});
