import { PoolClient } from 'pg';
import { CITY_TIMEZONE } from '../common/city-day';
import { FactKind } from '../facts/facts';
import type { DatabaseService } from '../infrastructure/database.service';
import { GOALS, GoalKind, canClaim, daysLeft, goalOfWeek, targetFor, weekOf, worth } from './goals.rules';

type Db = Pick<DatabaseService, 'query'>;

export interface GoalState {
  week: string;
  goal: GoalKind;
  target: number;
  city: number;
  mine: number;
  claimed: boolean;
  daysLeft: number;
}

const since = (from: string) => `f.created_at >= ${from}::date::timestamp AT TIME ZONE $1`;

/// Creates the week's goal the first time it is needed: how many people worked last week sets the target.
async function ensureGoal(db: Db, week: string) {
  const known = await db.query<{ kind: string; target: number }>('SELECT kind, target FROM city_goals WHERE week = $1', [week]);
  if (known.rows[0]) return known.rows[0];
  const goal = goalOfWeek(week);
  const active = await db.query<{ n: string }>(
    `SELECT COUNT(DISTINCT f.character_id) AS n FROM facts f
     WHERE f.created_at >= ($2::date - 7)::timestamp AT TIME ZONE $1 AND f.created_at < $2::date::timestamp AT TIME ZONE $1`,
    [CITY_TIMEZONE, week],
  );
  const created = await db.query<{ kind: string; target: number }>(
    `INSERT INTO city_goals (week, kind, target) VALUES ($1, $2, $3)
     ON CONFLICT (week) DO UPDATE SET week = city_goals.week RETURNING kind, target`,
    [week, goal.id, targetFor(goal, Number(active.rows[0].n))],
  );
  return created.rows[0];
}

export async function goalState(db: Db, characterId: string, day: string): Promise<GoalState> {
  const week = weekOf(day);
  const row = await ensureGoal(db, week);
  const goal = GOALS.find((g) => g.id === row.kind)!;
  const kinds = Object.keys(goal.weights);
  const totals = await db.query<{ character_id: string; kind: FactKind; amount: string }>(
    `SELECT f.character_id, f.kind, SUM(f.amount) AS amount FROM facts f
     WHERE ${since('$2')} AND f.kind = ANY($3) GROUP BY f.character_id, f.kind`,
    [CITY_TIMEZONE, week, kinds],
  );
  const claim = await db.query('SELECT 1 FROM goal_claims WHERE character_id = $1 AND week = $2', [characterId, week]);
  return {
    week,
    goal,
    target: row.target,
    city: worth(goal, totals.rows),
    mine: worth(goal, totals.rows.filter((r) => r.character_id === characterId)),
    claimed: claim.rowCount === 1,
    daysLeft: daysLeft(day),
  };
}

export const claimable = (s: GoalState) => canClaim(s.goal, s.city, s.target, s.mine, s.claimed);

/// Inside the transaction: the claim row is what stops a second payment.
export async function claimRow(client: PoolClient, characterId: string, week: string, paid: number) {
  const res = await client.query(
    'INSERT INTO goal_claims (character_id, week, paid) VALUES ($1, $2, $3) ON CONFLICT DO NOTHING',
    [characterId, week, paid],
  );
  return res.rowCount === 1;
}
