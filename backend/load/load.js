// Load on the backend as the game server would put it there: PLAYERS people playing for
// MINUTES. It creates real accounts, so point it at a throwaway environment (infra/load-test.sh).
const { auth, characters, economy, inventory, jobs, supply, ops, call, player } = require('../test/support');
const { DEPOT } = require('../dist/jobs/job.rules');
const { WAREHOUSE } = require('../dist/supply/supply.rules');

const PLAYERS = Number(process.env.PLAYERS ?? 50);
const MINUTES = Number(process.env.MINUTES ?? 1);
const PAUSE_MS = Number(process.env.PAUSE_MS ?? 1000); // between one person's actions
const P95_LIMIT_MS = 250;

const times = new Map();
let failures = 0;
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

async function timed(client, method, request) {
  const started = performance.now();
  try {
    return await call(client, method, request);
  } catch (err) {
    if (++failures <= 5) console.error(`${method}: ${err.message}`);
  } finally {
    const list = times.get(method) ?? [];
    list.push(performance.now() - started);
    times.set(method, list);
  }
}

const actions = [
  (me) => timed(characters, 'SaveCharacterState', { ...me, health: 90, armor: 0, transform: { position: DEPOT } }),
  (me) => timed(economy, 'GetBalance', me),
  (me) => timed(inventory, 'GetInventory', me),
  (me) => timed(supply, 'Harvest', { ...me, at: WAREHOUSE }),
  async (me) => {
    await timed(jobs, 'StartDelivery', { ...me, at: DEPOT });
    await timed(jobs, 'CancelDelivery', { ...me, at: DEPOT });
  },
  (me) => timed(auth, 'Heartbeat', { sessions: [{ accountId: me.accountId, sessionToken: me.sessionToken }] }),
];

async function live(me, until) {
  await sleep(Math.random() * PAUSE_MS);
  while (Date.now() < until) {
    await actions[Math.floor(Math.random() * actions.length)](me);
    await sleep(PAUSE_MS * (0.5 + Math.random()));
  }
}

const percentile = (sorted, p) => sorted[Math.min(sorted.length - 1, Math.floor((sorted.length * p) / 100))];

async function main() {
  const people = [];
  for (let i = 0; i < PLAYERS; i += 10) {
    people.push(...(await Promise.all(Array.from({ length: Math.min(10, PLAYERS - i) }, () => player()))));
  }
  console.log(`${PLAYERS} personas durante ${MINUTES} min`);
  const until = Date.now() + MINUTES * 60_000;
  const report = setInterval(() => {
    void timed(ops, 'ReportHealth', { serverId: 'load', players: PLAYERS, tickAvgMs: 5, tickMaxMs: 5 });
  }, 30_000);
  await Promise.all(people.map((me) => live(me, until)));
  clearInterval(report);

  let worst = 0;
  console.log('método                  llamadas   p50   p95   p99 (ms)');
  for (const [method, list] of times) {
    list.sort((a, b) => a - b);
    const [p50, p95, p99] = [50, 95, 99].map((p) => percentile(list, p));
    worst = Math.max(worst, p95);
    console.log(
      `${method.padEnd(24)}${String(list.length).padStart(8)}${[p50, p95, p99].map((n) => n.toFixed(0).padStart(6)).join('')}`,
    );
  }
  console.log(`fallos: ${failures}`);
  if (failures || worst > P95_LIMIT_MS) process.exitCode = 1;
}

main();
