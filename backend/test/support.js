// Shared gRPC clients and fixtures for the integration tests.
const assert = require('node:assert');
const { join } = require('node:path');
const { randomBytes } = require('node:crypto');
const grpc = require('@grpc/grpc-js');
const protoLoader = require('@grpc/proto-loader');
const { Client } = require('pg');

const root = process.env.PROTO_DIR ?? join(__dirname, '..', '..', 'proto');
const pkg = grpc.loadPackageDefinition(
  protoLoader.loadSync(['auth/auth.proto', 'character/character.proto', 'admin/admin.proto', 'economy/economy.proto', 'world/world.proto', 'inventory/inventory.proto', 'jobs/jobs.proto', 'vehicles/vehicles.proto', 'scenery/scenery.proto', 'guide/guide.proto', 'board/board.proto', 'work/work.proto', 'moderation/moderation.proto', 'ops/ops.proto'], {
    includeDirs: [root],
    defaults: true,
  }),
).rp;

const address = process.env.BACKEND_ADDRESS ?? '127.0.0.1:50051';
const creds = grpc.credentials.createInsecure();
const auth = new pkg.auth.AuthService(address, creds);
const admin = new pkg.admin.AdminService(address, creds);
const economy = new pkg.economy.EconomyService(address, creds);
const world = new pkg.world.WorldService(address, creds);
const inventory = new pkg.inventory.InventoryService(address, creds);
const jobs = new pkg.jobs.JobService(address, creds);
const vehicles = new pkg.vehicles.VehicleService(address, creds);
const scenery = new pkg.scenery.SceneryService(address, creds);
const guide = new pkg.guide.GuideService(address, creds);
const board = new pkg.board.BoardService(address, creds);
const work = new pkg.work.WorkService(address, creds);
const moderation = new pkg.moderation.ModerationService(address, creds);
const ops = new pkg.ops.OpsService(address, creds);
const characters = new pkg.character.CharacterService(address, creds);

function call(client, method, request, secret = process.env.GRPC_SHARED_SECRET) {
  const metadata = new grpc.Metadata();
  metadata.set('x-server-secret', secret);
  return new Promise((resolve, reject) => {
    client[method](request, metadata, (err, res) => (err ? reject(err) : resolve(res)));
  });
}

const letters = () =>
  [...randomBytes(8)].map((b) => String.fromCharCode(97 + (b % 26))).join('');

async function newAccount(serverId = 'test-1') {
  const username = `u_${letters()}`;
  const res = await call(auth, 'Register', { username, password: 'secreta123', serverId });
  assert.equal(res.status, 1);
  return { username, session: { accountId: res.accountId, sessionToken: res.sessionToken } };
}

async function newCharacter(session) {
  const name = letters();
  const res = await call(characters, 'CreateCharacter', {
    ...session,
    name: `${name[0].toUpperCase()}${name.slice(1)}_Prueba`,
  });
  assert.equal(res.status, 1);
  return res.character.id;
}

module.exports = { grpc, auth, admin, economy, world, inventory, jobs, vehicles, scenery, characters, guide, board, work, moderation, ops, call, letters, newAccount, newCharacter };

/// A logged-in person with a character, ready to use as a request's caller fields.
/// Without errands for the day, which would pay at unexpected moments: see `errands`.
async function player() {
  const { session } = await newAccount();
  const who = { ...session, characterId: await newCharacter(session) };
  if (process.env.DATABASE_URL) await module.exports.quiet(who);
  return who;
}

/// Runs a query against the database, when the tests can reach it.
async function sql(text, params) {
  const db = new Client({ connectionString: process.env.DATABASE_URL });
  await db.connect();
  try {
    return (await db.query(text, params)).rows;
  } finally {
    await db.end();
  }
}

async function staffPlayer(level) {
  const p = await player();
  await sql('UPDATE accounts SET staff_level = $2 WHERE id = $1', [p.accountId, level]);
  return p;
}

module.exports.player = player;
module.exports.staffPlayer = staffPlayer;
module.exports.sql = sql;

/// Gives the person these errands today (none by default), so that tests counting
/// money are not surprised by one being completed on the way.
async function errands(who, ids = []) {
  const { cityDay } = require('../dist/common/city-day');
  await sql(
    `INSERT INTO errand_days (character_id, day, errands) VALUES ($1, $2, $3)
     ON CONFLICT (character_id, day) DO UPDATE SET errands = EXCLUDED.errands`,
    [who.characterId, cityDay(), ids],
  );
  return who;
}

module.exports.errands = errands;
module.exports.quiet = (who) => errands(who);

/// Catches one fish for real (Hook, then Land won), skipping the waiting the fight would take.
async function fishOnce(who, at = require('../dist/jobs/job.rules').FISHING_SPOT) {
  for (let i = 0; i < 40; i++) {
    await sql("UPDATE job_progress SET last_at = NOW() - INTERVAL '1 minute' WHERE character_id = $1 AND job = 'fishing'", [who.characterId]);
    const hook = await call(module.exports.jobs, 'Hook', { ...who, at });
    if (hook.status !== 1) return hook;
    if (!hook.bite) continue;
    await sql("UPDATE fish_hooks SET hooked_at = NOW() - make_interval(secs => (fatigue_ms + 1000) / 1000.0) WHERE character_id = $1", [who.characterId]);
    const landed = await call(module.exports.jobs, 'Land', { ...who, at, won: true, durationMs: hook.fatigueMs });
    await sql("UPDATE job_progress SET last_at = NOW() - INTERVAL '1 minute' WHERE character_id = $1 AND job = 'fishing'", [who.characterId]);
    return landed;
  }
  throw new Error('nothing ever bit');
}
module.exports.fishOnce = fishOnce;

/// Does a whole route, skipping the waits. `crew` are others who come along and are at every stop.
/// Returns the last answer, the one that pays, with `mine` for what the first one got.
async function workOnce(who, kind = 'truck', crew = []) {
  const { DEPOT } = require('../dist/jobs/job.rules');
  const started = await call(work, 'Start', { ...who, at: DEPOT, kind });
  if (started.status !== 1) return started;
  for (const other of crew) assert.equal((await call(work, 'Join', { ...other, at: DEPOT, run: started.run.id })).status, 1);
  const present = crew.map((c) => c.characterId);
  let { run } = started;
  for (;;) {
    await sql('UPDATE work_runs SET not_before = NOW() WHERE id = $1', [run.id]);
    const done = await call(work, 'Arrive', { ...who, at: run.position, run: run.id, stop: run.stop, present });
    assert.equal(done.status, 1, done.message);
    if (done.finished) return { ...done, mine: done.payments.find((p) => p.characterId === who.characterId) };
    run = done.run;
  }
}
module.exports.workOnce = workOnce;
