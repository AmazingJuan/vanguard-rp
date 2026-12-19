/// Pay for playing, with no database or game.
export const PAYDAY_SECONDS = 3600; // of activity between paychecks
export const PAYDAYS_PER_DAY = 3;
/// A save counts for at most this long, however late it arrives.
export const MAX_CREDIT_SECONDS = 60;
/// Standing still is not playing: they must have moved this far since the last save.
export const MOVED_METRES = 3;

/// $100 and $10 more per level, up to $250.
export const paydayAmount = (level: number) => Math.min(250, 100 + 10 * level);

export interface Spot {
  x: number;
  y: number;
  z: number;
  interior: number;
}

/// How much of the time since the last save was activity: they moved, or they
/// did something (`worked`: a fact since then), as fishing and packing crates are
/// done standing still.
export function activeCredit(elapsedSeconds: number, before: Spot, now: Spot, worked = false): number {
  const moved = before.interior !== now.interior || Math.hypot(now.x - before.x, now.y - before.y, now.z - before.z) > MOVED_METRES;
  if (!(moved || worked) || !(elapsedSeconds > 0)) return 0;
  return Math.min(Math.floor(elapsedSeconds), MAX_CREDIT_SECONDS);
}
