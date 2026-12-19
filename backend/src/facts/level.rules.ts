/// Experience and levels of the character, with no database or game.
import type { FactKind } from './facts';

export const MAX_LEVEL = 50;

/// Per unit done. Buying and selling give none: only work does.
export const XP_PER_UNIT: Record<FactKind, number> = {
  delivery: 10,
  freight: 20,
  packing: 2,
  fish: 3,
  fish_sold: 0,
  food_bought: 0,
  refuel: 0,
  repair: 0,
  clothes: 0,
  parcel_late: 0,
};

/// Experience needed to be level `n`: 0, 100, 300, 600, 1000...
export const xpForLevel = (n: number) => 50 * n * (n - 1);

export function levelFor(xp: number): number {
  let level = 1;
  while (level < MAX_LEVEL && xp >= xpForLevel(level + 1)) level++;
  return level;
}

/// Experience left for the next level, or undefined at the top.
export function xpToNext(xp: number): number | undefined {
  const level = levelFor(xp);
  return level >= MAX_LEVEL ? undefined : xpForLevel(level + 1) - xp;
}

/// How full the bar of the current level is, 0 to 99 (100 never: that is the next level).
export function levelProgress(xp: number): { level: number; percent: number } {
  const level = levelFor(xp);
  if (level >= MAX_LEVEL) return { level, percent: 100 };
  const floor = xpForLevel(level);
  return { level, percent: Math.floor(((xp - floor) * 100) / (xpForLevel(level + 1) - floor)) };
}

/// What each level opens, always something to play and never power in combat.
/// `playable` is false until the thing exists: only what can be played is announced.
export const UNLOCKS: { level: number; text: string; playable: boolean }[] = [
  { level: 2, text: 'paquetes urgentes', playable: false },
  { level: 3, text: 'paquetes frágiles', playable: false },
  { level: 3, text: 'encargos de gasolina y taller', playable: true },
  { level: 4, text: 'rutas de tres paradas', playable: false },
  { level: 5, text: 'encargos difíciles de los vecinos', playable: true },
  { level: 7, text: 'pesca nocturna de especies raras', playable: false },
  { level: 10, text: 'el título «Conocido en la ciudad»', playable: true },
];

export const unlocksAt = (level: number) => UNLOCKS.filter((u) => u.level === level && u.playable).map((u) => u.text);

export const TITLE_LEVEL = 10;
export const titleFor = (level: number): string | undefined => (level >= TITLE_LEVEL ? 'Conocido en la ciudad' : undefined);
