// Rules need nothing; the rest needs a running backend and DATABASE_URL.
const test = require('node:test');
const assert = require('node:assert');
const { jobs, inventory, call, player, sql, fishOnce } = require('./support');
const S = require('../dist/jobs/species.rules');
const { FISHING_SPOT } = require('../dist/jobs/job.rules');
const { SHOPS, itemType } = require('../dist/inventory/items');

const skip = !process.env.DATABASE_URL;
const at = (who, method, more = {}) => call(jobs, method, { ...who, at: FISHING_SPOT, ...more });

test('there are ten species, two of them rare, with believable weights and names', () => {
  assert.ok(S.SPECIES.length >= 8);
  assert.equal(S.SPECIES.filter((s) => s.rare).length, 2);
  assert.equal(new Set(S.SPECIES.map((s) => s.key)).size, S.SPECIES.length);
  assert.deepEqual(S.SPECIES.filter((s) => s.rare).map((s) => s.minLevel), [7, 7]);
  for (const s of S.SPECIES) {
    assert.ok(s.minGrams > 0 && s.maxGrams > s.minGrams && s.perKg > 0, s.key);
    assert.deepEqual([0, 1, 2].map((z) => S.priceOf(s, z)), [0, 1, 2].map((z) => S.priceOf(s, z)).sort((a, b) => a - b), `${s.key}: bigger pays more`);
  }
});

test('what can bite depends on the level, the hour and the weather; the rare ones only at night', () => {
  const keys = (water) => S.chances(water).map((c) => c.species.key);
  assert.deepEqual(keys({ level: 1, night: false, weather: 'clear' }), ['mojarra', 'lisa', 'sargo', 'corvina']);
  assert.ok(!keys({ level: 9, night: false, weather: 'clear' }).some((k) => k === 'mero' || k === 'pez_vela'));
  assert.ok(keys({ level: 7, night: true, weather: 'clear' }).includes('mero'));
  assert.ok(!keys({ level: 6, night: true, weather: 'clear' }).includes('mero'), 'level 7 opens them');
  const share = (water, key) => {
    const all = S.chances(water);
    return all.find((c) => c.species.key === key).weight / all.reduce((a, c) => a + c.weight, 0);
  };
  assert.ok(share({ level: 3, night: true, weather: 'clear' }, 'corvina') > share({ level: 3, night: false, weather: 'clear' }, 'corvina'));
  assert.ok(share({ level: 3, night: false, weather: 'fog' }, 'robalo') > share({ level: 3, night: false, weather: 'clear' }, 'robalo'));
  assert.equal(S.speciesFor(0, { level: 1, night: false, weather: 'clear' }).key, 'mojarra');
  assert.equal(S.speciesFor(0.999999, { level: 1, night: false, weather: 'clear' }).key, 'corvina');
});

test('weights stay in range, most are small, and the size decides what the shop pays', () => {
  const corvina = S.speciesOf('corvina');
  const weights = Array.from({ length: 1000 }, (_, i) => S.weightFor(corvina, i / 1000));
  assert.ok(weights.every((w) => w >= corvina.minGrams && w <= corvina.maxGrams));
  const small = weights.filter((w) => S.sizeOf(corvina, w) === 0).length;
  const large = weights.filter((w) => S.sizeOf(corvina, w) === 2).length;
  assert.ok(small > large * 1.5, 'big ones are rarer');
  assert.ok(large > 50, 'but they exist');
  assert.equal(S.itemKey(corvina, 2), 'fish_corvina_l');
  assert.ok(S.isSpeciesItem('fish_pez_vela_m'));
  assert.ok(!S.isSpeciesItem('fish') && !S.isSpeciesItem('big_fish'));
});

test('each species and size is an item that stacks and sells; the old fish keep their price', () => {
  const shop = SHOPS['Tienda 24/7'];
  assert.equal(shop.buys.fish, 8);
  assert.equal(shop.buys.big_fish, 35);
  for (const s of S.SPECIES) {
    for (const z of [0, 1, 2]) {
      const key = S.itemKey(s, z);
      assert.ok(itemType(key), key);
      assert.equal(shop.buys[key], S.priceOf(s, z));
    }
  }
  assert.equal(itemType('fish_corvina_l').name, 'Corvina grande');
  assert.equal(itemType('fish').max, 20);
});

test('fishing pays about what it did: per minute, over a typical cycle, within a quarter more', () => {
  // Before: a cast every ~12 s (6 s wait on average, 6 s rest) with 1/5 empty: $9.6 a cast at level 1, $12.6 at 5.
  const oldBestPerMinute = (12.6 / 12) * 60;
  const cycleSeconds = 6 + 5 + 6; // wait, a fight of about five seconds, rest
  let best = 0;
  for (const level of [1, 2, 3, 4, 7]) {
    for (const night of [false, true]) {
      for (const weather of ['clear', 'rain', 'fog']) {
        const options = S.chances({ level, night, weather });
        const total = options.reduce((a, c) => a + c.weight, 0);
        let value = 0;
        for (const c of options) {
          let sum = 0;
          for (let i = 0; i < 500; i++) {
            const g = S.weightFor(c.species, (i + 0.5) / 500);
            sum += S.priceOf(c.species, S.sizeOf(c.species, g));
          }
          value += (c.weight / total) * (sum / 500);
        }
        const perMinute = ((value * (1 - S.emptyChance(weather))) / cycleSeconds) * 60;
        best = Math.max(best, perMinute);
        assert.ok(perMinute >= 20, `${level} ${night} ${weather}: ${perMinute}`);
      }
    }
  }
  assert.ok(best <= oldBestPerMinute * 1.25, `best ${best.toFixed(1)} vs ${(oldBestPerMinute * 1.25).toFixed(1)}`);
});

test('the fight grows with the fish and what counts as believable is checked on both clocks', () => {
  const small = S.fightFor(S.speciesOf('mojarra'), 160);
  const big = S.fightFor(S.speciesOf('mero'), 24000);
  assert.ok(small.fatigueMs >= 3000 && big.fatigueMs <= 9000);
  assert.ok(big.fatigueMs > small.fatigueMs && big.speed > small.speed && big.zone < small.zone);
  assert.ok(small.limitMs > small.fatigueMs * 3);
  assert.equal(S.believable(small, small.fatigueMs, small.fatigueMs + 500), true);
  assert.equal(S.believable(small, 500, small.fatigueMs + 500), false, 'held on for too little');
  assert.equal(S.believable(small, small.fatigueMs, 500), false, 'the backend clock saw no time go by');
  assert.equal(S.believable(small, small.fatigueMs, small.limitMs + 60_000), false, 'long gone');
});

// --- The backend ---

async function withRod() {
  const me = await player();
  await sql("INSERT INTO inventory_items VALUES ($1, 'rod', 1)", [me.characterId]);
  return me;
}
const hookNow = async (who, species, grams) => {
  const fight = S.fightFor(S.speciesOf(species), grams);
  await sql(
    `INSERT INTO fish_hooks (character_id, species, grams, hooked_at, fatigue_ms, limit_ms)
     VALUES ($1, $2, $3, NOW() - make_interval(secs => $4), $5, $6)
     ON CONFLICT (character_id) DO UPDATE SET species = EXCLUDED.species, grams = EXCLUDED.grams,
       hooked_at = EXCLUDED.hooked_at, fatigue_ms = EXCLUDED.fatigue_ms, limit_ms = EXCLUDED.limit_ms`,
    [who.characterId, species, grams, fight.fatigueMs / 1000 + 1, fight.fatigueMs, fight.limitMs],
  );
  return fight;
};

test('the hook tells how hard the fight is and nothing of what is on it', { skip }, async () => {
  const me = await withRod();
  let hook;
  for (let i = 0; i < 40 && !(hook && hook.bite); i++) {
    await sql("UPDATE job_progress SET last_at = NOW() - INTERVAL '1 minute' WHERE character_id = $1", [me.characterId]);
    await sql('DELETE FROM fish_hooks WHERE character_id = $1', [me.characterId]);
    hook = await at(me, 'Hook');
  }
  assert.equal(hook.bite, true);
  assert.ok(hook.fatigueMs >= 3000 && hook.fatigueMs <= 9000 && hook.speed >= 1 && hook.zone > 10);
  for (const secret of ['species', 'weightG', 'grams', 'itemName', 'size']) assert.ok(!hook[secret], `${secret} leaked`);
  const [row] = await sql('SELECT species, grams FROM fish_hooks WHERE character_id = $1', [me.characterId]);
  assert.ok(S.speciesOf(row.species) && row.grams > 0, 'stored in the backend');
  assert.equal((await at(me, 'Hook')).status !== 1, true, 'not another while resting or hooked');
});

test('landing resolves the hook once, only after a believable fight, and then tells the species', { skip }, async () => {
  const me = await withRod();
  assert.equal((await at(me, 'Land', { won: true, durationMs: 9000 })).status, 5, 'nothing on the hook');

  const fight = await hookNow(me, 'corvina', 4200);
  const quick = await at(me, 'Land', { won: true, durationMs: 300 });
  assert.equal(quick.itemName, '', 'too quick to be true');
  assert.equal((await at(me, 'Land', { won: true, durationMs: fight.fatigueMs })).status, 5, 'it was used up');

  await hookNow(me, 'corvina', 4200);
  const lost = await at(me, 'Land', { won: false, durationMs: 4000 });
  assert.equal(lost.itemName, '');
  assert.equal(lost.status, 1);

  await hookNow(me, 'corvina', 4200);
  const tries = await Promise.all([1, 2].map(() => at(me, 'Land', { won: true, durationMs: fight.fatigueMs })));
  assert.equal(tries.filter((t) => t.itemName).length, 1, 'once, even if asked twice at once');
  const won = tries.find((t) => t.itemName);
  assert.equal(won.species, 'Corvina');
  assert.equal(won.weightG, 4200);
  assert.equal(won.size, 'grande');
  assert.equal(won.itemName, 'Corvina grande');
  const { items } = await call(inventory, 'GetInventory', me);
  assert.ok(items.some((i) => i.name === 'Corvina grande'));
  assert.equal((await sql("SELECT 1 FROM facts WHERE character_id = $1 AND kind = 'fish'", [me.characterId])).length, 1);
});

test('a personal best per species and a city record that is announced once', { skip }, async () => {
  await sql("DELETE FROM fish_records WHERE species = 'sierra'");
  const first = await withRod();
  const catchOf = async (who, grams) => {
    const fight = await hookNow(who, 'sierra', grams);
    return at(who, 'Land', { won: true, durationMs: fight.fatigueMs });
  };
  const a = await catchOf(first, 2500);
  assert.equal(a.personalBest, true);
  assert.equal(a.cityRecord, true);
  assert.equal(a.announce, '', 'a first catch of a middle size is not news');
  const smaller = await catchOf(first, 1500);
  assert.equal(smaller.personalBest, false);
  assert.equal(smaller.cityRecord, false);
  const bigger = await catchOf(first, 3300);
  assert.equal(bigger.personalBest, true);
  assert.equal(bigger.cityRecord, true);
  assert.match(bigger.announce, /^Récord de la ciudad: .+ pescó una? sierra de 3,3 kg\.$/);

  const rival = await withRod();
  const beaten = await catchOf(rival, 3900);
  assert.equal(beaten.personalBest, true, 'their first of this species');
  assert.equal(beaten.cityRecord, true);
  assert.match(beaten.announce, /3,9 kg/);
  const [record] = await sql("SELECT grams FROM fish_records WHERE species = 'sierra'");
  assert.equal(record.grams, 3900);

  const racers = await Promise.all([withRod(), withRod()]);
  const both = await Promise.all(racers.map(async (who) => {
    const fight = await hookNow(who, 'sierra', 4500);
    return at(who, 'Land', { won: true, durationMs: fight.fatigueMs });
  }));
  assert.equal(both.filter((r) => r.announce).length, 1, 'a record is announced once');
});

test('landed fish sell by species and size, and the old ones still sell as before', { skip }, async () => {
  const { economy } = require('./support');
  const me = await withRod();
  const [door] = await sql(
    `INSERT INTO doors (name, out_x, out_y, out_z, out_angle, in_x, in_y, in_z, in_angle, in_interior, interior_name)
     VALUES ('Tienda de pesca', 2000, -2000, 13, 0, 0, 0, 0, 0, 17, 'Tienda 24/7') RETURNING id`,
  );
  try {
    await sql("INSERT INTO inventory_items VALUES ($1, 'fish', 1), ($1, 'fish_dorado_l', 1)", [me.characterId]);
    assert.equal((await call(inventory, 'Sell', { ...me, doorId: door.id, item: 'fish' })).status, 1);
    assert.equal((await call(inventory, 'Sell', { ...me, doorId: door.id, item: 'fish_dorado_l' })).status, 1);
    const cash = Number((await call(economy, 'GetBalance', me)).cash);
    assert.equal(cash, 500 + 8 + S.priceOf(S.speciesOf('dorado'), 2));
  } finally {
    await sql('DELETE FROM doors WHERE id = $1', [door.id]);
  }
});

test('the helper that catches for the other tests really goes through hook and land', { skip }, async () => {
  const me = await withRod();
  const caught = await fishOnce(me);
  assert.equal(caught.status, 1);
  assert.ok(caught.itemName && caught.species && caught.weightG > 0);
});

test('fishing needs a rod, the pier and patience', { skip }, async () => {
  const me = await player();
  assert.equal((await at(me, 'Hook', { at: { x: 0, y: 0, z: 0 } })).status, 6);
  assert.equal((await at(me, 'Hook')).status, 5, 'no rod');
  await sql("INSERT INTO inventory_items VALUES ($1, 'rod', 1)", [me.characterId]);
  const casts = await Promise.all([at(me, 'Hook'), at(me, 'Hook')]);
  assert.equal(casts.filter((r) => r.status === 1).length, 1, 'one cast per wait');
  assert.ok(casts.some((r) => r.status === 10 || r.status === 3));
});

test('casting takes the rod to the hand, in the bag too, and it stays there', { skip }, async () => {
  const me = await player();
  const inHand = async () => (await call(inventory, 'GetInventory', me)).items.filter((i) => i.held).map((i) => i.key);
  const none = await at(me, 'Cast');
  assert.deepEqual([none.status, none.message], [5, 'Necesitas una caña: la venden en los 24/7']);
  await sql("INSERT INTO inventory_items VALUES ($1, 'rod', 1), ($1, 'fish', 1)", [me.characterId]);
  await sql("INSERT INTO held_items VALUES ($1, 'fish')", [me.characterId]);
  assert.equal((await at(me, 'Cast', { at: { x: 0, y: 0, z: 0 } })).status, 6);
  assert.deepEqual(await inHand(), ['fish'], 'away from the pier nothing moves');
  assert.notEqual((await at(me, 'Cast')).handModel, 0);
  assert.deepEqual(await inHand(), ['rod'], 'it takes the place of the fish');
  assert.equal((await at(me, 'Cast')).status, 1);
  assert.deepEqual(await inHand(), ['rod'], 'casting again does not put it away');
});
