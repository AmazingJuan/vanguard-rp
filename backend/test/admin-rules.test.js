const test = require('node:test');
const assert = require('node:assert');
const { Action, denialReason } = require('../dist/admin/admin.rules');

const base = { actorLevel: 2, targetLevel: 0, self: false, reason: 'motivo', banHours: 24 };
const allowed = (changes) => denialReason({ ...base, ...changes }) === null;

test('staff actions depend on rank, reason and duration', () => {
  assert.equal(allowed({ action: Action.BAN }), true);
  assert.equal(allowed({ action: Action.BAN, actorLevel: 1 }), false);
  assert.equal(allowed({ action: Action.BAN, banHours: 0 }), false);
  assert.equal(allowed({ action: Action.KICK, reason: '  ' }), false);
  assert.equal(allowed({ action: Action.KICK, targetLevel: 2 }), false);
  assert.equal(allowed({ action: Action.GOTO, targetLevel: 3 }), true);
  assert.equal(allowed({ action: Action.SPECTATE, targetLevel: 3 }), true);
  assert.equal(allowed({ action: Action.BRING, self: true }), false);
  assert.equal(allowed({ action: Action.SUICIDE, self: true }), true);
  assert.equal(allowed({ action: Action.TELEPORT, self: true }), true);
  assert.equal(allowed({ action: Action.TELEPORT, self: true, actorLevel: 0 }), false);
  assert.equal(allowed({ action: Action.TELEPORT, self: false }), false);
  assert.equal(allowed({ action: Action.SUICIDE, self: true, actorLevel: 0 }), false);
});
