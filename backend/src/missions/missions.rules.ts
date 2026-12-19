/// Daily missions, with no database or game.
import { createHash } from 'crypto';
import type { FactKind } from '../facts/facts';

export interface Mission {
  id: string;
  /// What counts towards it.
  kind: FactKind;
  target: number;
  reward: number;
  name: string;
}

/// Made of what can already be done, so any of them can be finished alone.
export const MISSIONS: Mission[] = [
  { id: 'deliveries', kind: 'delivery', target: 3, reward: 100, name: 'Reparte 3 paquetes' },
  { id: 'freight', kind: 'freight', target: 1, reward: 150, name: 'Lleva comida a una tienda' },
  { id: 'crates', kind: 'packing', target: 5, reward: 70, name: 'Prepara 5 cajas de comida' },
  { id: 'fishing', kind: 'fish', target: 5, reward: 90, name: 'Pesca 5 peces' },
  { id: 'fish_sales', kind: 'fish_sold', target: 5, reward: 60, name: 'Vende 5 pescados' },
  { id: 'meal', kind: 'food_bought', target: 1, reward: 60, name: 'Compra algo de comer' },
];

export const MISSIONS_PER_DAY = 3;
export const ALL_DONE_BONUS = 150;
export const BONUS_CLAIM = 'all';

export const CITY_TIMEZONE = process.env.CITY_TIMEZONE ?? 'America/Bogota';

/// The calendar day in the city, as YYYY-MM-DD. It changes at its midnight.
export function cityDay(now: Date = new Date(), timeZone = CITY_TIMEZONE): string {
  return new Intl.DateTimeFormat('en-CA', { timeZone, year: 'numeric', month: '2-digit', day: '2-digit' }).format(now);
}

/// The same three for the same character and day, however many times they come back.
/// Never two of the same kind: every mission here counts a different one.
export function missionsFor(characterId: string, day: string): Mission[] {
  const seed = createHash('sha256').update(`${characterId}:${day}`).digest();
  const pool = [...MISSIONS];
  for (let i = pool.length - 1; i > 0; i--) {
    const j = seed[i] % (i + 1);
    [pool[i], pool[j]] = [pool[j], pool[i]];
  }
  return pool.slice(0, MISSIONS_PER_DAY);
}
