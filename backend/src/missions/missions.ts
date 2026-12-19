import { PoolClient } from 'pg';
import { NoteKind } from '../common/progress';
import { reward } from '../economy/ledger';
import { DatabaseService } from '../infrastructure/database.service';
import type { FactKind, Progress } from '../facts/facts';
import {
  ALL_DONE_BONUS,
  BONUS_CLAIM,
  CITY_TIMEZONE,
  MISSIONS_PER_DAY,
  Mission,
  cityDay,
  missionsFor,
} from './missions.rules';

/// Progress is counted from facts since the city's midnight: there is no counter to drift.
export async function doneToday(
  client: Pick<DatabaseService, 'query'>,
  characterId: string,
  kind: FactKind,
  day: string,
): Promise<number> {
  const res = await client.query<{ total: number }>(
    `SELECT COALESCE(SUM(amount), 0)::int AS total FROM facts
     WHERE character_id = $1 AND kind = $2 AND created_at >= $3::date::timestamp AT TIME ZONE $4`,
    [characterId, kind, day, CITY_TIMEZONE],
  );
  return res.rows[0].total;
}

/// Pays the missions a new fact has just completed, once each, and the bonus for
/// finishing the day's three. Call it from `record`, inside the transaction.
export async function settle(client: PoolClient, characterId: string, kind: FactKind, progress: Progress) {
  const day = cityDay();
  const claim = async (mission: string, paid: number) => {
    const res = await client.query(
      `INSERT INTO mission_claims (character_id, day, mission, paid) VALUES ($1, $2, $3, $4)
       ON CONFLICT DO NOTHING`,
      [characterId, day, mission, paid],
    );
    return res.rowCount === 1;
  };

  let paidNow = false;
  for (const mission of missionsFor(characterId, day).filter((m) => m.kind === kind)) {
    if ((await doneToday(client, characterId, kind, day)) < mission.target) continue;
    if (!(await claim(mission.id, mission.reward))) continue;
    await reward(client, characterId, mission.reward, 'mission');
    progress.notes.push({ kind: NoteKind.ERRAND, title: 'Misión cumplida', text: mission.name, money: mission.reward });
    paidNow = true;
  }
  if (!paidNow) return;

  const claimed = await client.query<{ n: number }>(
    'SELECT COUNT(*)::int AS n FROM mission_claims WHERE character_id = $1 AND day = $2 AND mission <> $3',
    [characterId, day, BONUS_CLAIM],
  );
  if (claimed.rows[0].n >= MISSIONS_PER_DAY && (await claim(BONUS_CLAIM, ALL_DONE_BONUS))) {
    await reward(client, characterId, ALL_DONE_BONUS, 'mission_bonus');
    progress.notes.push({ kind: NoteKind.ERRAND, title: 'Las tres de hoy', text: 'Bonificación del día', money: ALL_DONE_BONUS });
  }
}

export interface MissionStatus {
  mission: Mission;
  done: number;
  paid: boolean;
}

/// Today's missions of a character, with how far along each one is.
export async function missionsToday(db: Pick<DatabaseService, 'query'>, characterId: string) {
  const day = cityDay();
  const claims = await db.query<{ mission: string }>(
    'SELECT mission FROM mission_claims WHERE character_id = $1 AND day = $2',
    [characterId, day],
  );
  const claimed = new Set(claims.rows.map((r) => r.mission));
  const status: MissionStatus[] = [];
  for (const mission of missionsFor(characterId, day)) {
    const done = await doneToday(db, characterId, mission.kind, day);
    status.push({ mission, done: Math.min(done, mission.target), paid: claimed.has(mission.id) });
  }
  return { missions: status, bonusPaid: claimed.has(BONUS_CLAIM) };
}
