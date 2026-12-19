// Writes game-server/tests/fixtures/real_texts.hpp from the real catalogues.
// With --check <file> it only says whether that file is current.
const fs = require('fs');
const path = require('path');
const { realTexts } = require('../test/real-texts');

const q = (s) => JSON.stringify(s);
const { cards, board, speech } = realTexts();
const lines = [
  '// Written by backend/scripts/dump-texts.js: do not edit. The backend test texts.test.js checks it is current.',
  '#pragma once',
  '',
  'namespace rp::fixtures {',
  '',
  'struct RealCard { const char* title; const char* text; };',
  'struct RealErrand { const char* neighbour; const char* title; const char* step; const char* hint; };',
  '',
  'inline constexpr RealCard kCards[] = {',
  ...cards.map(([t, x]) => '    {' + q(t) + ', ' + q(x) + '},'),
  '};',
  '',
  'inline constexpr RealErrand kErrands[] = {',
  ...board.map(([n, t, s, h]) => '    {' + [n, t, s, h].map(q).join(', ') + '},'),
  '};',
  '',
  'struct RealSpeech { int page; const char* text; };',
  'inline constexpr RealSpeech kSpeech[] = {',
  ...speech.map(([p, t]) => '    {' + p + ', ' + q(t) + '},'),
  '};',
  '',
  '}  // namespace rp::fixtures',
  '',
];
const out = lines.join('\n');
if (process.argv[2] === '--check') {
  process.exit(fs.readFileSync(process.argv[3], 'utf8') === out ? 0 : 1);
}
fs.writeFileSync(path.join(__dirname, '../../game-server/tests/fixtures/real_texts.hpp'), out);
