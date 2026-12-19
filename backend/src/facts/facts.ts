import { PoolClient } from 'pg';
import { skyAt } from '../world/clock.rules';
import { settle } from '../missions/missions';
import { levelFor, XP_PER_UNIT } from './level.rules';

/// Things a character has done. Levels, missions and the board are built on them.
export type FactKind = 'delivery' | 'freight' | 'packing' | 'fish' | 'fish_sold' | 'food_bought';

export interface FactDetails {
  /// Units done (fish, crates), not money.
  amount?: number;
  at?: { x: number; y: number };
}

/// What the person must be told about besides the action itself (rp.common.Progress).
export interface Progress {
  notes: string[];
}

/// Notes a finished action. Call it inside the transaction of the action, after
/// locking the character: if the action is undone, so is the fact. Call it
/// before reading the balance to show, since it may pay a mission.
export async function record(
  client: PoolClient,
  characterId: string,
  kind: FactKind,
  { amount = 1, at }: FactDetails = {},
): Promise<Progress> {
  const sky = skyAt();
  await client.query(
    'INSERT INTO facts (character_id, kind, amount, x, y, night, weather) VALUES ($1, $2, $3, $4, $5, $6, $7)',
    [characterId, kind, amount, at?.x ?? null, at?.y ?? null, sky.night, sky.weather],
  );
  const progress: Progress = { notes: [] };
  const gained = XP_PER_UNIT[kind] * amount;
  if (gained > 0) {
    const res = await client.query<{ xp: number }>(
      'UPDATE characters SET xp = xp + $2 WHERE id = $1 RETURNING xp',
      [characterId, gained],
    );
    const now = levelFor(res.rows[0].xp);
    if (now > levelFor(res.rows[0].xp - gained)) progress.notes.push(`¡Subes al nivel ${now}!`);
  }
  await settle(client, characterId, kind, progress);
  return progress;
}
