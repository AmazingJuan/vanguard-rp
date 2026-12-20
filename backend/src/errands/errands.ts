import { PoolClient } from 'pg';
import { Note, NoteKind, Progress } from '../common/progress';
import { reward } from '../economy/ledger';
import { levelFor } from '../facts/level.rules';
import type { DatabaseService } from '../infrastructure/database.service';
import { CITY_TIMEZONE, cityDay } from '../common/city-day';
import { cityDayEnd } from '../common/city-day';
import { OUTFITS } from '../inventory/clothes';
import { modelOf, repairCost } from '../vehicles/vehicle.rules';
import { RAIN_HORIZON_SECONDS, RAIN_MIN_SECONDS, rainWindow } from '../world/clock.rules';
import {
  Advance,
  Eligibility,
  Errand,
  FactRow,
  advance,
  errandOf,
  errandsFor,
  payWithStreak,
  placeOf,
  streakAfter,
  streakPercent,
} from './errands.rules';

type Db = Pick<DatabaseService, 'query'>;

/// What this person can do today, so that nobody is given an errand they cannot finish:
/// rain only when it will rain soon enough, vehicle errands only with a vehicle that needs it,
/// clothes only with an outfit they can pay and do not own.
export async function eligibilityOf(db: Db, characterId: string, now: Date = new Date()): Promise<Eligibility> {
  const rain = rainWindow(now, cityDayEnd(now), RAIN_HORIZON_SECONDS, RAIN_MIN_SECONDS) !== null;
  const cars = await db.query<{ model_key: string; fuel: number; health: number; panels: number; doors: number; lights: number; tyres: number }>(
    'SELECT model_key, fuel, health, panels, doors, lights, tyres FROM vehicles WHERE owner_character_id = $1 AND NOT impounded',
    [characterId],
  );
  const refuel = cars.rows.some((c) => (modelOf(c.model_key)?.tank ?? 0) - c.fuel >= 1);
  const repair = cars.rows.some((c) => repairCost(c) > 0);
  const owned = await db.query<{ skin_id: number }>('SELECT skin_id FROM wardrobe WHERE character_id = $1', [characterId]);
  const cash = await db.query<{ cash: string }>('SELECT cash FROM characters WHERE id = $1', [characterId]);
  const have = new Set(owned.rows.map((r) => r.skin_id));
  const cheapest = Math.min(...OUTFITS.filter((o) => !have.has(o.skin)).map((o) => o.price));
  return { rain, refuel, repair, clothes: Number(cash.rows[0]?.cash ?? 0) >= cheapest };
}

/// The three errands of a person today, chosen the first time they are asked and then kept.
export async function errandsOfDay(db: Db, characterId: string, day: string): Promise<Errand[]> {
  const stored = await db.query<{ errands: string[] }>(
    'SELECT errands FROM errand_days WHERE character_id = $1 AND day = $2',
    [characterId, day],
  );
  if (stored.rows[0]) return stored.rows[0].errands.flatMap((id) => errandOf(id) ?? []);
  const xp = await db.query<{ xp: number }>('SELECT xp FROM characters WHERE id = $1', [characterId]);
  const picked = errandsFor(characterId, day, levelFor(xp.rows[0]?.xp ?? 0), await eligibilityOf(db, characterId));
  const saved = await db.query<{ errands: string[] }>(
    `INSERT INTO errand_days (character_id, day, errands) VALUES ($1, $2, $3)
     ON CONFLICT (character_id, day) DO UPDATE SET errands = errand_days.errands RETURNING errands`,
    [characterId, day, picked.map((e) => e.id)],
  );
  return saved.rows[0].errands.flatMap((id) => errandOf(id) ?? []);
}

/// The facts of the city's day that came after the errands were handed out, in the order they happened.
/// (A fact and the errands it creates share a transaction, and so a moment: that one counts.)
export async function factsOfDay(db: Db, characterId: string, day: string): Promise<FactRow[]> {
  const res = await db.query<FactRow>(
    `SELECT f.kind, f.amount, f.night, f.weather FROM facts f
     JOIN errand_days d ON d.character_id = f.character_id AND d.day = $2::date
     WHERE f.character_id = $1 AND f.created_at >= GREATEST($2::date::timestamp AT TIME ZONE $3, d.assigned_at)
     ORDER BY f.id`,
    [characterId, day, CITY_TIMEZONE],
  );
  return res.rows;
}

export interface Streak {
  days: number;
  lastDay: string | null;
}

export async function streakOf(db: Db, characterId: string): Promise<Streak> {
  const res = await db.query<{ days: number; last_day: string }>(
    "SELECT days, to_char(last_day, 'YYYY-MM-DD') AS last_day FROM errand_streaks WHERE character_id = $1",
    [characterId],
  );
  return res.rows[0] ? { days: res.rows[0].days, lastDay: res.rows[0].last_day } : { days: 0, lastDay: null };
}

export interface ErrandStatus {
  errand: Errand;
  advance: Advance;
  paid: number | null;
}

/// Today's errands with how far along each one is and what each paid.
export async function errandStatus(db: Db, characterId: string, day: string): Promise<ErrandStatus[]> {
  const errands = await errandsOfDay(db, characterId, day);
  const facts = await factsOfDay(db, characterId, day);
  const claims = await db.query<{ errand: string; paid: string }>(
    'SELECT errand, paid FROM errand_claims WHERE character_id = $1 AND day = $2',
    [characterId, day],
  );
  const paid = new Map(claims.rows.map((r) => [r.errand, Number(r.paid)]));
  return errands.map((errand) => ({ errand, advance: advance(errand, facts), paid: paid.get(errand.id) ?? null }));
}

/// After a new fact: tells each errand it moved, and pays those it completed, once.
/// Call it from `record`, inside the transaction, with the character locked.
export async function settle(client: PoolClient, characterId: string, progress: Progress) {
  const day = cityDay();
  const errands = await errandsOfDay(client, characterId, day);
  const facts = await factsOfDay(client, characterId, day);
  const before = facts.slice(0, -1); // the last one is what was just recorded
  for (const errand of errands) {
    const was = advance(errand, before);
    const now = advance(errand, facts);
    if (now.done) {
      // Also one that was finished before and never paid; the claim keeps it to once.
      await pay(client, characterId, day, errand, progress);
      continue;
    }
    if (now.step <= was.step) continue;
    progress.notes.push(stepNote(errand, now));
  }
}

function stepNote(errand: Errand, now: Advance): Note {
  const next = errand.steps[now.step];
  const place = placeOf(errand, now);
  return {
    kind: NoteKind.ERRAND,
    title: errand.title,
    text: `Hecho. Ahora: ${next.label}`,
    markName: place?.name,
    mark: place?.position,
  };
}

async function pay(client: PoolClient, characterId: string, day: string, errand: Errand, progress: Progress) {
  // The claim is what makes it once: the loser of two simultaneous calls gets no row.
  const claim = await client.query(
    `INSERT INTO errand_claims (character_id, day, errand, paid) VALUES ($1, $2, $3, 1) ON CONFLICT DO NOTHING`,
    [characterId, day, errand.id],
  );
  if (claim.rowCount !== 1) return false;

  const streak = await streakOf(client, characterId);
  const first = streak.lastDay !== day;
  const days = streakAfter(streak.days, streak.lastDay, day);
  if (first) {
    await client.query(
      `INSERT INTO errand_streaks (character_id, days, last_day) VALUES ($1, $2, $3)
       ON CONFLICT (character_id) DO UPDATE SET days = EXCLUDED.days, last_day = EXCLUDED.last_day`,
      [characterId, days, day],
    );
  }
  const paid = payWithStreak(errand.pay, days);
  await client.query('UPDATE errand_claims SET paid = $4 WHERE character_id = $1 AND day = $2 AND errand = $3', [
    characterId, day, errand.id, paid,
  ]);
  await reward(client, characterId, paid, 'errand');
  progress.notes.push({
    kind: NoteKind.ERRAND,
    title: 'Encargo cumplido',
    text: `${errand.title}  +$${paid}`,
    money: paid,
  });
  if (first && streakPercent(days) > 0) {
    progress.notes.push({
      kind: NoteKind.INFO,
      title: `Racha de ${days} días`,
      text: `+${streakPercent(days)} % en tus encargos`,
    });
  }
  return true;
}

