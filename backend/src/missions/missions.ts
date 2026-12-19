import { PoolClient } from 'pg';
import { reward } from '../economy/ledger';
import type { FactKind, Progress } from '../facts/facts';
import {
  ALL_DONE_BONUS,
  BONUS_CLAIM,
  CITY_TIMEZONE,
  MISSIONS_PER_DAY,
  cityDay,
  missionsFor,
} from './missions.rules';

/// Progress is counted from facts since the city's midnight: there is no counter to drift.
export async function doneToday(
  client: Pick<PoolClient, 'query'>,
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
    progress.notes.push(`Misión cumplida: ${mission.name}. +$${mission.reward}`);
    paidNow = true;
  }
  if (!paidNow) return;

  const claimed = await client.query<{ n: number }>(
    'SELECT COUNT(*)::int AS n FROM mission_claims WHERE character_id = $1 AND day = $2 AND mission <> $3',
    [characterId, day, BONUS_CLAIM],
  );
  if (claimed.rows[0].n >= MISSIONS_PER_DAY && (await claim(BONUS_CLAIM, ALL_DONE_BONUS))) {
    await reward(client, characterId, ALL_DONE_BONUS, 'mission_bonus');
    progress.notes.push(`¡Las tres misiones de hoy! +$${ALL_DONE_BONUS}`);
  }
}
