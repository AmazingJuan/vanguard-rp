// Rules need nothing; the rest needs a running backend and DATABASE_URL.
const test = require('node:test');
const assert = require('node:assert');
const { inventory, jobs, economy, board, call, errands, player, sql } = require('./support');
const { cityDay } = require('../dist/common/city-day');
const { DEPOT } = require('../dist/jobs/job.rules');
const R = require('../dist/errands/errands.rules');
const { NEIGHBOURS } = require('../dist/neighbours/neighbours.rules');

const skip = !process.env.DATABASE_URL;
const fact = (kind, amount = 1, extra = {}) => ({ kind, amount, night: false, weather: 'clear', ...extra });
const get = (id) => R.errandOf(id);

test('the catalogue has enough errands, each with its place in the effort scale', () => {
  assert.ok(R.ERRANDS.length >= 15);
  assert.equal(new Set(R.ERRANDS.map((e) => e.id)).size, R.ERRANDS.length);
  assert.deepEqual([...new Set(R.ERRANDS.map((e) => e.neighbour))].sort(), NEIGHBOURS.map((n) => n.id).sort());
  const pay = { short: [60, 90], medium: [110, 160], long: [200, 260] };
  for (const e of R.ERRANDS) {
    const [min, max] = pay[e.length];
    assert.ok(e.pay >= min && e.pay <= max, `${e.id} pays ${e.pay}`);
    assert.ok(e.steps.length >= 1 && e.steps.length <= 3, e.id);
    assert.ok(e.title.length <= 24, `${e.id} title`);
    assert.ok(e.steps.every((s) => s.label.length <= 28 && s.amount > 0), `${e.id} labels fit a card`);
    assert.ok(e.asks.length <= 230 && e.thanks.length <= 100, `${e.id} lines fit the chat`);
  }
  for (const n of NEIGHBOURS) {
    for (const length of ['short', 'medium', 'long']) {
      assert.ok(R.ERRANDS.some((e) => e.neighbour === n.id && e.length === length && !e.minLevel), `${n.id} ${length}`);
    }
  }
  assert.ok(R.ERRANDS.some((e) => e.steps.some((s) => s.when === 'night')));
  assert.ok(R.ERRANDS.some((e) => e.steps.some((s) => s.when === 'rain')));
  assert.ok(R.ERRANDS.some((e) => e.clean));
});

test('progress goes through the steps in order and a fact counts once', () => {
  const nevera = get('marta_nevera'); // fish 3, sell 3, freight 1
  assert.deepEqual(R.advance(nevera, []), { step: 0, got: 0, done: false });
  assert.deepEqual(R.advance(nevera, [fact('fish', 2)]), { step: 0, got: 2, done: false });
  assert.deepEqual(R.advance(nevera, [fact('fish', 2), fact('fish', 2)]), { step: 1, got: 0, done: false }, 'the surplus is lost');
  const sold = [fact('fish_sold', 3), fact('fish', 3), fact('fish_sold', 3)];
  assert.deepEqual(R.advance(nevera, sold), { step: 2, got: 0, done: false }, 'sales before the fish do not count');
  assert.equal(R.advance(nevera, [...sold, fact('freight')]).done, true);
  assert.deepEqual(R.advance(nevera, [fact('fish', 9)]), { step: 1, got: 0, done: false }, 'one fact never gives two steps');
});

test('night and rain count only when the fact says so', () => {
  const night = get('aurelio_madrugada');
  assert.equal(R.advance(night, [fact('fish', 3)]).step, 0);
  assert.equal(R.advance(night, [fact('fish', 3, { night: null, weather: null })]).step, 0, 'old facts have no moment');
  assert.equal(R.advance(night, [fact('fish', 3, { night: true })]).done, true);
  const rain = get('aurelio_lluvia');
  assert.equal(R.advance(rain, [fact('fish', 3, { weather: 'rain' })]).step, 1);
  assert.equal(R.advance(rain, [fact('fish', 3, { weather: 'fog' })]).step, 0);
});

test('a parcel that expires sends a clean errand back to the start', () => {
  const exam = get('ivan_examen'); // delivery 3, freight 1, clean
  assert.deepEqual(R.advance(exam, [fact('delivery', 2), fact('parcel_late'), fact('delivery', 2)]), { step: 0, got: 2, done: false });
  const plain = get('chucho_maraton');
  assert.equal(R.advance(plain, [fact('delivery', 3), fact('parcel_late'), fact('delivery', 2)]).done, true);
  assert.equal(R.percentDone(get('chucho_tres'), R.advance(get('chucho_tres'), [fact('delivery', 1)])), 33);
  assert.equal(R.percentDone(nevera(), { step: 1, got: 1, done: false }), 57);
});
function nevera() { return get('marta_nevera'); }

test('each day brings a long, a medium and a short errand from three different people', () => {
  const id = '3f2c1a9e-8a55-4c1e-9a43-5f0f5d1a7b11';
  const today = R.errandsFor(id, '2026-03-01', 1);
  assert.deepEqual(today.map((e) => e.length), ['long', 'medium', 'short']);
  assert.equal(new Set(today.map((e) => e.neighbour)).size, 3);
  assert.deepEqual(R.errandsFor(id, '2026-03-01', 1), today, 'coming back changes nothing');
  const seen = new Set();
  for (let d = 1; d <= 28; d++) seen.add(R.errandsFor(id, `2026-02-${String(d).padStart(2, '0')}`, 1).map((e) => e.id).join());
  assert.ok(seen.size > 15, 'days differ');
});

test('level opens the harder errands, and only then', () => {
  let hard = 0;
  for (let i = 0; i < 300; i++) {
    const low = R.errandsFor(`char-${i}`, '2026-03-01', 4);
    assert.ok(low.every((e) => !e.minLevel || e.minLevel <= 4));
    if (R.errandsFor(`char-${i}`, '2026-03-01', 5).some((e) => e.minLevel === 5)) hard++;
  }
  assert.ok(hard > 30, 'a fair share of the five and above get a hard one');
  const level1 = new Set(R.errandsFor('x', '2026-03-01', 1).concat(R.errandsFor('y', '2026-03-02', 2)).map((e) => e.minLevel ?? 0));
  assert.ok(!level1.has(3) && !level1.has(5));
});

test('the streak grows by day, halves after a miss and adds ten percent a day up to fifty', () => {
  assert.equal(R.streakAfter(0, null, '2026-03-10'), 1);
  assert.equal(R.streakAfter(3, '2026-03-09', '2026-03-10'), 4);
  assert.equal(R.streakAfter(3, '2026-03-10', '2026-03-10'), 3, 'a second errand the same day');
  assert.equal(R.streakAfter(6, '2026-03-07', '2026-03-10'), 4, 'a miss halves it, it does not erase it');
  assert.equal(R.streakAfter(6, '2026-02-27', '2026-03-10'), 4);
  assert.equal(R.streakShown(6, '2026-03-07', '2026-03-10'), 3);
  assert.equal(R.streakShown(6, '2026-03-09', '2026-03-10'), 6);
  assert.deepEqual([0, 1, 2, 4, 6, 9].map(R.streakPercent), [0, 0, 10, 30, 50, 50]);
  assert.equal(R.payWithStreak(70, 3), 84);
  assert.equal(R.payWithStreak(70, 1), 70);
});

const cash = async (who) => Number((await call(economy, 'GetBalance', who)).cash);
const claims = (who) => sql('SELECT errand, paid FROM errand_claims WHERE character_id = $1 ORDER BY errand', [who.characterId]);
const streak = async (who) => (await sql("SELECT days, to_char(last_day, 'YYYY-MM-DD') AS last_day FROM errand_streaks WHERE character_id = $1", [who.characterId]))[0];

async function shop() {
  const [door] = await sql(
    `INSERT INTO doors (name, out_x, out_y, out_z, out_angle, in_x, in_y, in_z, in_angle, in_interior, interior_name)
     VALUES ('Prueba de encargos', 2000, -2000, 13, 0, 0, 0, 0, 0, 17, 'Tienda 24/7') RETURNING id`,
  );
  await sql('INSERT INTO shop_stock (door_id, units) VALUES ($1, 30) ON CONFLICT (door_id) DO UPDATE SET units = 30', [door.id]);
  return door.id;
}

test('a finished errand pays once, with the news and the cash already counted', { skip }, async () => {
  const me = await errands(await player(), ['chucho_primero']);
  const order = await call(jobs, 'StartDelivery', { ...me, at: DEPOT });
  await sql('UPDATE deliveries SET not_before = NOW() WHERE character_id = $1', [me.characterId]);
  const done = await call(jobs, 'FinishDelivery', { ...me, at: order.position });
  const card = done.progress.notes.find((n) => n.title === 'Encargo cumplido');
  assert.ok(card, 'told');
  assert.equal(Number(card.money), 70);
  assert.equal(Number(done.cash), 500 + Number(order.pay) + 70);
  assert.equal(await cash(me), Number(done.cash));
  assert.deepEqual((await claims(me)).map((c) => [c.errand, Number(c.paid)]), [['chucho_primero', 70]]);
  assert.deepEqual(await streak(me), { days: 1, last_day: cityDay() });
});

test('two sales at once finish an errand once', { skip }, async () => {
  const me = await errands(await player(), ['ivan_ahorro']); // fish 2, then sell 2
  const door = await shop();
  try {
    await sql("INSERT INTO inventory_items VALUES ($1, 'fish', 2)", [me.characterId]);
    await sql("INSERT INTO facts (character_id, kind, amount, night, weather) VALUES ($1, 'fish', 2, false, 'clear')", [me.characterId]);
    const sales = await Promise.all([1, 2].map(() => call(inventory, 'Sell', { ...me, doorId: door, item: 'fish' })));
    assert.ok(sales.every((s) => s.status === 1));
    assert.equal(sales.flatMap((s) => s.progress.notes).filter((n) => n.title === 'Encargo cumplido').length, 1, 'told once');
    assert.deepEqual((await claims(me)).map((c) => c.errand), ['ivan_ahorro']);
    assert.equal((await sql("SELECT amount FROM money_movements WHERE to_character_id = $1 AND reason = 'errand'", [me.characterId])).length, 1);
    assert.equal(await cash(me), 500 + 2 * 8 + 120);
  } finally {
    await sql('DELETE FROM doors WHERE id = $1', [door]);
  }
});

test('each finished step says so and offers the next place', { skip }, async () => {
  const me = await errands(await player(), ['ivan_ahorro']);
  const door = await shop();
  try {
    await sql("INSERT INTO inventory_items VALUES ($1, 'fish', 2)", [me.characterId]);
    await sql("INSERT INTO facts (character_id, kind, amount, night, weather) VALUES ($1, 'fish', 1, false, 'clear')", [me.characterId]);
    await sql("INSERT INTO inventory_items VALUES ($1, 'rod', 1)", [me.characterId]);
    const { FISHING_SPOT } = require('../dist/jobs/job.rules');
    for (let i = 0; i < 4; i++) {
      const cast = await call(jobs, 'Fish', { ...me, at: FISHING_SPOT });
      if (cast.status === 1 && cast.itemName) {
        const step = cast.progress.notes.find((n) => n.title === 'Lo que se gana');
        assert.match(step.text, /Hecho\. Ahora: Vende 2 pescados/);
        assert.equal(step.markName, '', 'selling has no fixed place');
        return;
      }
      await sql("UPDATE job_progress SET last_at = NOW() - INTERVAL '1 minute' WHERE character_id = $1", [me.characterId]);
    }
  } finally {
    await sql('DELETE FROM doors WHERE id = $1', [door]);
  }
});

test('the streak raises what errands pay, and a miss only halves it', { skip }, async () => {
  const me = await errands(await player(), ['chucho_primero']);
  await sql("INSERT INTO errand_streaks (character_id, days, last_day) VALUES ($1, 2, ($2::date - 1))", [me.characterId, cityDay()]);
  const order = await call(jobs, 'StartDelivery', { ...me, at: DEPOT });
  await sql('UPDATE deliveries SET not_before = NOW() WHERE character_id = $1', [me.characterId]);
  const done = await call(jobs, 'FinishDelivery', { ...me, at: order.position });
  const notes = done.progress.notes;
  assert.equal(Number(notes.find((n) => n.title === 'Encargo cumplido').money), 84, '70 plus 20 % on the third day');
  assert.ok(notes.some((n) => /Racha de 3/.test(n.title)));
  assert.deepEqual(await streak(me), { days: 3, last_day: cityDay() });

  const lapsed = await errands(await player(), ['chucho_primero']);
  await sql("INSERT INTO errand_streaks (character_id, days, last_day) VALUES ($1, 6, ($2::date - 4))", [lapsed.characterId, cityDay()]);
  const second = await call(jobs, 'StartDelivery', { ...lapsed, at: DEPOT });
  await sql('UPDATE deliveries SET not_before = NOW() WHERE character_id = $1', [lapsed.characterId]);
  await call(jobs, 'FinishDelivery', { ...lapsed, at: second.position });
  assert.deepEqual(await streak(lapsed), { days: 4, last_day: cityDay() });
});

test('the errands of the day are kept when the level changes, and old missions do not get in the way', { skip }, async () => {
  const me = await player();
  const first = await call(board, 'Get', me);
  assert.equal(first.errands.length, 0, 'the tests start without errands');
  await sql('DELETE FROM errand_days WHERE character_id = $1', [me.characterId]);
  const fresh = await call(board, 'Get', me);
  assert.equal(fresh.errands.length, 3);
  await sql('UPDATE characters SET xp = 5000 WHERE id = $1', [me.characterId]);
  const later = await call(board, 'Get', me);
  assert.deepEqual(later.errands.map((m) => m.title), fresh.errands.map((m) => m.title), 'a level halfway changes nothing');

  await sql("INSERT INTO mission_claims (character_id, day, mission, paid) VALUES ($1, $2, 'meal', 60), ($1, $2, 'all', 150)", [me.characterId, cityDay()]);
  const legacy = await call(board, 'Get', me);
  assert.equal(legacy.status, 1);
  assert.ok(legacy.errands.every((m) => !m.paid), 'what the old system paid is not an errand paid');
});

test('what was done before the errands were handed out does not count for them', { skip }, async () => {
  const me = await player();
  await sql('DELETE FROM errand_days WHERE character_id = $1', [me.characterId]);
  await sql(
    "INSERT INTO facts (character_id, kind, amount) SELECT $1, k, 20 FROM unnest(ARRAY['delivery','fish','fish_sold','packing','freight','food_bought']) AS k",
    [me.characterId],
  );
  const view = await call(board, 'Get', me);
  assert.equal(view.status, 1);
  assert.equal(view.errands.length, 3);
  assert.ok(view.errands.every((e) => e.percent === 0 && !e.paid && e.step.length > 0));
});
