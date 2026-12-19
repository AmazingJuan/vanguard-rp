/// The fish of the pier and how a fight with one goes, with no database or game.
import type { Weather } from '../world/clock.rules';

export interface Species {
  key: string;
  /// As they are called along the Latin American coasts.
  name: string;
  minGrams: number;
  maxGrams: number;
  /// Pesos per kilo, in the shop.
  perKg: number;
  /// Experience level that starts to find it.
  minLevel: number;
  /// Chance relative to the others when it can bite.
  rarity: number;
  /// Multipliers by the hour and weather; 1 when not listed.
  night: number;
  day: number;
  weather: Partial<Record<Weather, number>>;
  /// Only at night, and only for those with level for it.
  rare?: boolean;
}

export const SPECIES: Species[] = [
  { key: 'mojarra', name: 'Mojarra', minGrams: 150, maxGrams: 450, perKg: 28, minLevel: 1, rarity: 30, night: 0.6, day: 1.3, weather: { clear: 1.2 } },
  { key: 'lisa', name: 'Lisa', minGrams: 300, maxGrams: 1200, perKg: 15, minLevel: 1, rarity: 22, night: 0.8, day: 1.2, weather: { cloudy: 1.3 } },
  { key: 'sargo', name: 'Sargo', minGrams: 400, maxGrams: 1500, perKg: 15, minLevel: 1, rarity: 18, night: 1, day: 1, weather: {} },
  { key: 'corvina', name: 'Corvina', minGrams: 1000, maxGrams: 6000, perKg: 8.5, minLevel: 1, rarity: 12, night: 1.8, day: 0.6, weather: { rain: 1.5 } },
  { key: 'pargo', name: 'Pargo', minGrams: 800, maxGrams: 4000, perKg: 12, minLevel: 2, rarity: 10, night: 0.7, day: 1.4, weather: { clear: 1.3 } },
  { key: 'sierra', name: 'Sierra', minGrams: 1000, maxGrams: 5000, perKg: 9, minLevel: 2, rarity: 9, night: 1, day: 1, weather: { cloudy: 1.5 } },
  { key: 'robalo', name: 'Róbalo', minGrams: 1500, maxGrams: 7000, perKg: 10, minLevel: 3, rarity: 7, night: 1.2, day: 0.9, weather: { fog: 2, rain: 1.4 } },
  { key: 'dorado', name: 'Dorado', minGrams: 3000, maxGrams: 12000, perKg: 6.5, minLevel: 4, rarity: 5, night: 0.3, day: 1.6, weather: { clear: 1.5 } },
  { key: 'mero', name: 'Mero', minGrams: 5000, maxGrams: 25000, perKg: 6, minLevel: 7, rarity: 3, night: 1, day: 0, weather: {}, rare: true },
  { key: 'pez_vela', name: 'Pez vela', minGrams: 12000, maxGrams: 45000, perKg: 3.8, minLevel: 7, rarity: 1.5, night: 1, day: 0, weather: { clear: 1.3 }, rare: true },
];

export const speciesOf = (key: string) => SPECIES.find((s) => s.key === key);

/// Share of the cast that comes up empty, as before: one in five, one in ten with rain.
export const emptyChance = (weather: Weather) => (weather === 'rain' ? 0.1 : 0.2);

export interface Water {
  level: number;
  night: boolean;
  weather: Weather;
}

/// What can bite now and how likely each is.
export function chances(water: Water): { species: Species; weight: number }[] {
  return SPECIES.filter((s) => s.minLevel <= water.level && (!s.rare || water.night))
    .map((s) => ({
      species: s,
      weight: s.rarity * (water.night ? s.night : s.day) * (s.weather[water.weather] ?? 1),
    }))
    .filter((c) => c.weight > 0);
}

/// `roll` in [0, 1): the species that bit.
export function speciesFor(roll: number, water: Water): Species {
  const options = chances(water);
  let left = roll * options.reduce((sum, c) => sum + c.weight, 0);
  for (const c of options) {
    left -= c.weight;
    if (left < 0) return c.species;
  }
  return options[options.length - 1].species;
}

/// Most are small; the big ones are rare. `roll` in [0, 1).
export function weightFor(species: Species, roll: number): number {
  const share = roll * roll;
  return Math.round(species.minGrams + (species.maxGrams - species.minGrams) * share);
}

export type Size = 0 | 1 | 2;
export const SIZE_NAMES = ['pequeño', 'mediano', 'grande'] as const;
export const SIZE_KEYS = ['s', 'm', 'l'] as const;

/// Small below the first third of the range, large above two thirds.
export function sizeOf(species: Species, grams: number): Size {
  const share = (grams - species.minGrams) / (species.maxGrams - species.minGrams);
  return share < 0.2 ? 0 : share < 0.55 ? 1 : 2;
}

/// The middle of each size, which is what the shop pays for it.
export function priceOf(species: Species, size: Size): number {
  const bounds = [0, 0.2, 0.55, 1];
  const mid = species.minGrams + (species.maxGrams - species.minGrams) * ((bounds[size] + bounds[size + 1]) / 2);
  return Math.max(1, Math.round((mid / 1000) * species.perKg));
}

export const itemKey = (species: Species, size: Size) => `fish_${species.key}_${SIZE_KEYS[size]}`;
export const isSpeciesItem = (key: string) => /^fish_[a-z_]+_[sml]$/.test(key);

export function itemTypes() {
  const items: Record<string, { name: string; max: number; model: number }> = {};
  const buys: Record<string, number> = {};
  for (const s of SPECIES) {
    for (const size of [0, 1, 2] as Size[]) {
      items[itemKey(s, size)] = { name: `${s.name} ${SIZE_NAMES[size]}`, max: 10, model: 19630 };
      buys[itemKey(s, size)] = priceOf(s, size);
    }
  }
  return { items, buys };
}

export interface Fight {
  /// Time inside the zone that tires it.
  fatigueMs: number;
  /// How fast the zone moves, 1 to 10.
  speed: number;
  /// Width of the zone, percent of the bar.
  zone: number;
  /// It gets away after this.
  limitMs: number;
}

/// Bigger fish move more and tire later: between 3 and 9 seconds in the zone.
export function fightFor(species: Species, grams: number): Fight {
  const size = Math.max(0, Math.min(1, (grams - species.minGrams) / (species.maxGrams - species.minGrams)));
  const hard = species.rare ? 0.3 : 0;
  const t = Math.min(1, size * 0.7 + hard + species.minLevel * 0.02);
  const fatigueMs = Math.round((3000 + 6000 * t) / 100) * 100;
  return { fatigueMs, speed: Math.round(2 + 7 * t), zone: Math.round(36 - 16 * t), limitMs: fatigueMs * 3 + 6000 };
}

/// What counts as a believable fight: held on at least as long as the fatigue asks, and the
/// backend's own clock agrees that much time went by (a little less, for the network).
export function believable(fight: Fight, heldMs: number, elapsedMs: number): boolean {
  return heldMs >= fight.fatigueMs * 0.95 && elapsedMs >= fight.fatigueMs * 0.9 && elapsedMs <= fight.limitMs + 10_000;
}
