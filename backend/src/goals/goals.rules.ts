/// The weekly goal of the city, with no database or game: everyone's work counts
/// toward one number, and whoever helped enough gets paid once when it is reached.
import type { FactKind } from '../facts/facts';
import { dayNumber } from '../errands/errands.rules';

export interface GoalKind {
  id: string;
  title: string;
  /// How much each fact is worth toward the goal.
  weights: Partial<Record<FactKind, number>>;
  /// Of the target: what each active player of last week brings, on average.
  perPlayer: number;
  min: number;
  max: number;
  /// What one person must bring to be paid.
  minimum: number;
}

/// They rotate by week, so that every job is the city's priority from time to time.
export const GOALS: GoalKind[] = [
  { id: 'pantry', title: 'Despensas para el barrio', weights: { packing: 1, freight: 4 }, perPlayer: 14, min: 40, max: 600, minimum: 6 },
  { id: 'parcels', title: 'Paquetes sin retraso', weights: { delivery: 1 }, perPlayer: 6, min: 15, max: 300, minimum: 2 },
  { id: 'fish', title: 'Pescado fresco para todos', weights: { fish: 1 }, perPlayer: 10, min: 30, max: 500, minimum: 4 },
];

export const GOAL_PAY = 200;

/// The Monday of the week the day is in, as YYYY-MM-DD.
export function weekOf(day: string): string {
  const n = dayNumber(day);
  const sinceMonday = (n + 3) % 7; // 1970-01-01 was a Thursday
  return new Date((n - sinceMonday) * 86_400_000).toISOString().slice(0, 10);
}

export const daysLeft = (day: string) => 7 - ((dayNumber(day) + 3) % 7);

export const goalOfWeek = (week: string): GoalKind => GOALS[Math.floor(dayNumber(week) / 7) % GOALS.length];

/// Fixed when the week starts from how many people worked last week: no one can
/// move it afterwards, and a quiet week still has a reachable one.
export const targetFor = (goal: GoalKind, activeLastWeek: number) =>
  Math.min(goal.max, Math.max(goal.min, Math.round(activeLastWeek * goal.perPlayer)));

export function worth(goal: GoalKind, rows: { kind: FactKind; amount: number | string }[]): number {
  return rows.reduce((sum, r) => sum + (goal.weights[r.kind] ?? 0) * Number(r.amount), 0);
}

export const canClaim = (goal: GoalKind, city: number, target: number, mine: number, claimed: boolean) =>
  !claimed && city >= target && mine >= goal.minimum;
