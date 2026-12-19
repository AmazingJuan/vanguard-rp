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
