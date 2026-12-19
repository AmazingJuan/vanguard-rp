const test = require('node:test');
const assert = require('node:assert');
const { readFileSync } = require('node:fs');
const { join } = require('node:path');

const read = (path) => readFileSync(join(__dirname, '..', path), 'utf8');
const pairs = (text, regex) => Object.fromEntries([...text.matchAll(regex)].map((m) => [m[1], +m[2]]));

test('Status matches rp.common.StatusCode', () => {
  const proto = pairs(read('../proto/common/types.proto'), /STATUS_CODE_(\w+) = (\d+);/g);
  delete proto.UNSPECIFIED;
  assert.deepEqual(pairs(read('src/common/status.ts'), /^ {2}(\w+) = (\d+),/gm), proto);
});
