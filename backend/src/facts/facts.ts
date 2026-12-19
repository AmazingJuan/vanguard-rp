import { PoolClient } from 'pg';
import { skyAt } from '../world/clock.rules';
import { settle } from '../errands/errands';
import { NoteKind, Progress } from '../common/progress';
import { levelFor, levelProgress, unlocksAt, XP_PER_UNIT } from './level.rules';

/// Things a character has done. Levels, missions and the board are built on them.
export type { Progress } from '../common/progress';
export type FactKind =
  | 'delivery' | 'freight' | 'packing' | 'fish' | 'fish_sold' | 'food_bought'
  | 'refuel' | 'repair' | 'clothes' | 'parcel_late';

export interface FactDetails {
  /// Units done (fish, crates), not money.
  amount?: number;
  at?: { x: number; y: number };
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
    const after = res.rows[0].xp;
    const before = levelProgress(after - gained);
    const now = levelProgress(after);
    const leveledUp = now.level > before.level;
    progress.xp = {
      gained,
      level: now.level,
      fromPercent: before.percent,
      toPercent: leveledUp ? 100 : now.percent,
      leveledUp,
    };
    if (leveledUp) {
      const opens = unlocksAt(now.level);
      progress.notes.push({
        kind: NoteKind.LEVEL,
        title: `Nivel ${now.level}`,
        text: opens.length ? `Se abre: ${opens.join(' y ')}.` : 'Sigues creciendo en la ciudad.',
      });
    }
  }
  await settle(client, characterId, progress);
  return progress;
}
