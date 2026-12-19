// Needs a running backend and, to audit the ledger, DATABASE_URL.
const test = require('node:test');
const assert = require('node:assert');
const { randomUUID } = require('node:crypto');
const { Client } = require('pg');
const { auth, characters, economy, call, newAccount, newCharacter } = require('./support');

async function player() {
  const { session } = await newAccount();
  return { ...session, characterId: await newCharacter(session) };
}
const balance = async (p) => Number((await call(economy, 'GetBalance', p)).cash);
const pay = (from, to, amount, idempotencyKey = randomUUID()) =>
  call(economy, 'Pay', { ...from, targetCharacterId: to.characterId, amount, idempotencyKey });

test('repeating a payment with the same key moves money once', async () => {
  const [a, b] = [await player(), await player()];
  const key = randomUUID();
  const results = await Promise.all([pay(a, b, 100, key), pay(a, b, 100, key), pay(a, b, 100, key)]);
  assert.deepEqual(results.map((r) => r.status), [1, 1, 1]);
  assert.equal(await balance(a), 400);
  assert.equal(await balance(b), 600);
});

test('parallel payments never spend the same money twice', async () => {
  const [a, b] = [await player(), await player()];
  const results = await Promise.all(Array.from({ length: 10 }, () => pay(a, b, 100)));
  assert.equal(results.filter((r) => r.status === 1).length, 5);
  assert.equal(results.filter((r) => r.status === 13).length, 5);
  assert.equal(await balance(a), 0);
  assert.equal(await balance(b), 1000);
});

test('two people paying each other at once both succeed', async () => {
  const [a, b] = [await player(), await player()];
  const results = await Promise.all(
    Array.from({ length: 10 }, (_, i) => (i % 2 ? pay(a, b, 10) : pay(b, a, 10))),
  );
  assert.deepEqual(results.map((r) => r.status), Array(10).fill(1));
  assert.equal((await balance(a)) + (await balance(b)), 1000);
});

test('rejects bad amounts, self payments and grants without rank', async () => {
  const [a, b] = [await player(), await player()];
  assert.equal((await pay(a, b, 0)).status, 6);
  assert.equal((await pay(a, b, -50)).status, 6);
  assert.equal((await pay(a, a, 10)).status, 11);
  const grant = await call(economy, 'Grant', {
    ...a, targetCharacterId: a.characterId, amount: 10, idempotencyKey: randomUUID(),
  });
  assert.equal(grant.status, 11);
});

test('every balance matches the ledger', { skip: !process.env.DATABASE_URL }, async () => {
  const db = new Client({ connectionString: process.env.DATABASE_URL });
  await db.connect();
  const res = await db.query(`
    SELECT c.name FROM characters c
    WHERE c.cash <> (SELECT COALESCE(SUM(CASE WHEN to_character_id = c.id AND to_wallet = 'cash' THEN amount ELSE 0 END), 0)
                          - COALESCE(SUM(CASE WHEN from_character_id = c.id AND from_wallet = 'cash' THEN amount ELSE 0 END), 0)
                     FROM money_movements WHERE c.id IN (from_character_id, to_character_id))`);
  await db.end();
  assert.deepEqual(res.rows, []);
});
