// Every text the backend can put on a card or in the board, at its longest, built from the
// real catalogues. game-server/tests/fixtures/real_texts.hpp is written from it
// (node scripts/dump-texts.js) so that the layout tests of the game measure the uncut strings.
const E = require('../dist/errands/errands.rules');
const L = require('../dist/facts/level.rules');
const G = require('../dist/goals/goals.rules');
const N = require('../dist/neighbours/neighbours.rules');

function realTexts() {
  const cards = []; // [title, text] of a feed card
  const board = []; // [neighbour, title, step, hint] of an errand card
  for (const e of E.ERRANDS) {
    for (const s of e.steps) cards.push([e.title, 'Hecho. Ahora: ' + s.label]);
    cards.push(['Encargo cumplido', e.title + '  +$' + E.payWithStreak(e.pay, 6)]);
    const who = N.neighbourOf(e.neighbour);
    for (const s of e.steps) {
      const hint = s.when === 'rain' ? 'Próxima lluvia: en 1 h 59 min' : s.when === 'night' ? 'Solo vale de noche' : '';
      board.push([who.name, e.title, s.label, hint]);
    }
  }
  for (let level = 2; level <= L.MAX_LEVEL; level++) {
    const opens = L.unlocksAt(level);
    cards.push(['Nivel ' + level, opens.length ? 'Se abre: ' + opens.join(' y ') + '.' : 'Sigues creciendo en la ciudad.']);
  }
  cards.push(['Racha de 99 días', '+50 % en tus encargos']);
  cards.push(['Paga por jugar', 'Una hora de juego']);
  for (const g of G.GOALS) cards.push(['Meta de la semana', g.title + '  +$' + G.GOAL_PAY]);
  for (const extra of require('./real-texts-extra')()) cards.push(extra);
  // What neighbours say: [page, text]. Page 0 is the greeting (up to three lines together), 1 the errand.
  const speech = [];
  for (const n of N.NEIGHBOURS) for (const line of N.allGreetings(n.id)) speech.push([0, line]);
  for (const e of E.ERRANDS) {
    speech.push([1, e.asks]);
    speech.push([1, e.thanks]);
    for (const s of e.steps) speech.push([1, e.title + ': ' + s.label.toLowerCase() + '.']);
  }
  speech.push([1, 'Hoy no tengo nada para ti, pero pasa cuando quieras.']);
  speech.push([1, 'Próxima lluvia: en 1 h 59 min.']);
  return { cards, board, speech };
}

module.exports = { realTexts };
