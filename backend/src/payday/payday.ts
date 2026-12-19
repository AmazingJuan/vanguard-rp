import { PoolClient } from 'pg';
import { Note, NoteKind } from '../common/progress';
import { reward } from '../economy/ledger';
import { levelFor } from '../facts/level.rules';
import { cityDay } from '../missions/missions.rules';
import { PAYDAYS_PER_DAY, PAYDAY_SECONDS, paydayAmount } from './payday.rules';

export interface Payday {
  notes: Note[];
  /// Set only when something was paid.
  cash?: number;
}

/// Adds `credit` seconds of activity and pays a paycheck when an hour is full.
/// Call it inside a transaction with the character's row locked.
export async function credit(client: PoolClient, characterId: string, seconds: number): Promise<Payday> {
  const day = cityDay();
  const state = await client.query<{ active_seconds: number; xp: number; paid: number }>(
    `SELECT c.active_seconds, c.xp, COALESCE(p.paid, 0) AS paid
     FROM characters c LEFT JOIN paydays p ON p.character_id = c.id AND p.day = $2
     WHERE c.id = $1`,
    [characterId, day],
  );
  const { active_seconds: active, xp, paid } = state.rows[0];
  // Nothing piles up once the day's paychecks are in.
  if (paid >= PAYDAYS_PER_DAY) return { notes: [] };

  const total = active + seconds;
  if (total < PAYDAY_SECONDS) {
    await client.query('UPDATE characters SET active_seconds = $2 WHERE id = $1', [characterId, total]);
    return { notes: [] };
  }
  await client.query('UPDATE characters SET active_seconds = $2 WHERE id = $1', [characterId, total - PAYDAY_SECONDS]);
  await client.query(
    `INSERT INTO paydays (character_id, day, paid) VALUES ($1, $2, 1)
     ON CONFLICT (character_id, day) DO UPDATE SET paid = paydays.paid + 1`,
    [characterId, day],
  );
  const amount = paydayAmount(levelFor(xp));
  const { cash } = await reward(client, characterId, amount, 'payday');
  const note: Note = { kind: NoteKind.MONEY, title: 'Paga por jugar', text: 'Una hora de juego', money: amount };
  return { notes: [note], cash };
}
