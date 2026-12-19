const test = require('node:test');
const assert = require('node:assert');
const { ops, call } = require('./support');
const { problems, changes } = require('../dist/ops/ops.rules');
const { Metrics } = require('../dist/ops/metrics');

const fine = { databaseUp: true, gameSilence: 10, tickMaxMs: 8, calls: 100, errors: 0, backupHours: 3 };

test('each problem is noticed and announced once, and so is its end', () => {
  assert.deepEqual(problems(fine), {});
  const bad = problems({ databaseUp: false, gameSilence: 300, tickMaxMs: 900, calls: 100, errors: 50, backupHours: null });
  assert.deepEqual(Object.keys(bad).sort(), ['backup', 'database', 'errors', 'game', 'tick']);
  assert.equal(changes({}, bad).length, 5);
  assert.equal(changes(bad, bad).length, 0);
  assert.match(changes(bad, {})[0], /Resuelto/);
});

test('a game server that never reported or a quiet backend is not an alarm', () => {
  assert.deepEqual(problems({ ...fine, gameSilence: null, calls: 3, errors: 3, backupHours: undefined }), {});
});

test('metrics count calls and failures', () => {
  const m = new Metrics();
  m.record('Auth.login', 0.01, false);
  m.record('Auth.login', 3, true);
  assert.match(m.render(), /rp_grpc_requests_total\{method="Auth.login"\} 2/);
  assert.match(m.render(), /rp_grpc_errors_total\{method="Auth.login"\} 1/);
  assert.deepEqual(m.takeWindow(), { calls: 2, errors: 1 });
  assert.deepEqual(m.takeWindow(), { calls: 0, errors: 0 });
});

test('the game server can report its health', async () => {
  const res = await call(ops, 'ReportHealth', { serverId: 'test-1', players: 1, tickAvgMs: 5, tickMaxMs: 9 });
  assert.equal(res.status, 1);
});
