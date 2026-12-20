/// Numbers of the jobs, with no database or game.
import { placed } from '../common/test-airport';

export interface Point {
  x: number;
  y: number;
  z: number;
}

/// The job centre, next to where new people arrive.
export const DEPOT: Point = { x: 1622.0, y: -2324.0, z: 13.5 };

/// The pier of Santa Maria. At the airport there is no water: only a corner to cast from,
/// small so that it does not offer fishing next to everything else.
export const FISHING_SPOT: Point = placed({ x: 370.0, y: -2070.0, z: 7.8 }, { x: 1592.0, y: -2329.0, z: 13.55 });
export const FISHING_RADIUS = placed(60, 6);

export const FISH_COOLDOWN_SECONDS = 6;
export const MAX_LEVEL = 5;

export const distance = (a: Point, b: Point) => Math.hypot(a.x - b.x, a.y - b.y, a.z - b.z);

/// 5 jobs for level 1, 20 for 2, 45 for 3...
export const levelFor = (completed: number) => Math.min(MAX_LEVEL, Math.floor(Math.sqrt(completed / 5)));

export type Catch = 'fish' | 'big_fish' | null;

/// `roll` is uniform in [0, 1). Experience makes big ones likelier, and rain
/// makes fewer casts come back empty (one in ten instead of one in five).
export function catchFor(roll: number, level: number, raining = false): Catch {
  const big = 0.1 + level * 0.02;
  if (roll < big) return 'big_fish';
  return roll < (raining ? 0.9 : 0.8) ? 'fish' : null;
}
