import { Injectable } from '@nestjs/common';
import { randomInt } from 'crypto';
import { PoolClient } from 'pg';
import { Caller, CallerService } from '../auth/caller.service';
import { Rejected, refusal } from '../common/rejected';
import { Status } from '../common/status';
import { lockBalances } from '../economy/ledger';
import { record } from '../facts/facts';
import { levelFor as playerLevel } from '../facts/level.rules';
import { DatabaseService } from '../infrastructure/database.service';
import { add, equip, handModel, known, lockPockets } from '../inventory/pockets';
import { skyAt } from '../world/clock.rules';
import { FISHING_RADIUS, FISHING_SPOT, FISH_COOLDOWN_SECONDS, Point, distance, levelFor } from './job.rules';
import {
  SIZE_NAMES,
  Size,
  believable,
  emptyChance,
  fightFor,
  itemKey,
  sizeOf,
  speciesFor,
  speciesOf,
  weightFor,
} from './species.rules';

export interface JobRequest extends Caller {
  at?: Point;
  won?: boolean;
  durationMs?: number;
}

@Injectable()
export class JobService {
  constructor(
    private readonly db: DatabaseService,
    private readonly callers: CallerService,
  ) {}

  /// The line goes into the water: the rod comes out of the bag, and stays in the hand.
  cast(req: JobRequest) {
    return this.locked(req, async (client, me) => {
      await this.takeRod(client, me, req);
      return { handModel: await handModel(client, me) };
    });
  }

  /// Something bit. What is on the hook is decided here and kept; the person is told how hard
  /// the fight is and nothing about what it is until they land it.
  hook(req: JobRequest) {
    return this.locked(req, async (client, me) => {
      await this.takeRod(client, me, req);

      const progress = await this.progress(client, me, 'fishing');
      if (progress.restingMs > 0) throw new Rejected(Status.TOO_MANY_ATTEMPTS, 'Espera a que se calme el agua');
      const open = await client.query(
        `SELECT 1 FROM fish_hooks WHERE character_id = $1 AND NOW() < hooked_at + make_interval(secs => (limit_ms + 10000) / 1000.0)`,
        [me],
      );
      if (open.rows.length) throw new Rejected(Status.ALREADY_EXISTS, 'Ya tienes algo en el anzuelo');

      const sky = skyAt();
      // Resting also applies to an empty hook: it counts as a cast.
      await this.advance(client, me, 'fishing', 0);
      if (randomInt(1000) / 1000 < emptyChance(sky.weather)) {
        await client.query('DELETE FROM fish_hooks WHERE character_id = $1', [me]);
        return { bite: false, fatigueMs: 0, speed: 0, zone: 0, limitMs: 0 };
      }
      const xp = await client.query<{ xp: number }>('SELECT xp FROM characters WHERE id = $1', [me]);
      const species = speciesFor(randomInt(1_000_000) / 1_000_000, {
        level: playerLevel(xp.rows[0].xp),
        night: sky.night,
        weather: sky.weather,
      });
      const grams = weightFor(species, randomInt(1_000_000) / 1_000_000);
      const fight = fightFor(species, grams);
      await client.query(
        `INSERT INTO fish_hooks (character_id, species, grams, fatigue_ms, limit_ms) VALUES ($1, $2, $3, $4, $5)
         ON CONFLICT (character_id) DO UPDATE SET species = EXCLUDED.species, grams = EXCLUDED.grams,
           hooked_at = NOW(), fatigue_ms = EXCLUDED.fatigue_ms, limit_ms = EXCLUDED.limit_ms`,
        [me, species.key, grams, fight.fatigueMs, fight.limitMs],
      );
      return { bite: true, ...fight };
    });
  }

  /// The fight ended: resolved once, whatever the outcome.
  land(req: JobRequest) {
    return this.locked(req, async (client, me) => {
      const res = await client.query<{ species: string; grams: number; fatigue_ms: number; limit_ms: number; elapsed: string }>(
        `DELETE FROM fish_hooks WHERE character_id = $1
         RETURNING species, grams, fatigue_ms, limit_ms, EXTRACT(EPOCH FROM NOW() - hooked_at) * 1000 AS elapsed`,
        [me],
      );
      const hooked = res.rows[0];
      if (!hooked) throw new Rejected(Status.NOT_FOUND, 'No hay nada en el anzuelo');
      const { cash } = await lockBalances(client, me);
      const level = levelFor((await this.progress(client, me, 'fishing')).completed);
      if (!req.won) return { itemName: '', level, cash, message: 'Se escapó...' };

      const species = speciesOf(hooked.species)!;
      const fight = { fatigueMs: hooked.fatigue_ms, limitMs: hooked.limit_ms, speed: 0, zone: 0 };
      if (!believable(fight, Number(req.durationMs ?? 0), Number(hooked.elapsed))) {
        return { itemName: '', level, cash, message: 'Se escapó... el pez no se cansó tan pronto' };
      }

      const size = sizeOf(species, hooked.grams) as Size;
      const key = itemKey(species, size);
      const full = 'La mochila está llena de pescado: ve a venderlo';
      await add(client, me, key, full, 'No te queda hueco para el pescado');
      const completed = await this.advance(client, me, 'fishing', 1);
      const news = await record(client, me, 'fish', { at: req.at });

      const best = await client.query(
        `INSERT INTO fish_bests (character_id, species, grams) VALUES ($1, $2, $3)
         ON CONFLICT (character_id, species) DO UPDATE SET grams = EXCLUDED.grams, caught_at = NOW()
         WHERE fish_bests.grams < EXCLUDED.grams RETURNING 1`,
        [me, species.key, hooked.grams],
      );
      const name = (await client.query<{ name: string }>('SELECT name FROM characters WHERE id = $1', [me])).rows[0].name;
      const previous = await client.query<{ grams: number }>('SELECT grams FROM fish_records WHERE species = $1 FOR UPDATE', [
        species.key,
      ]);
      const cityRecord = await client.query(
        `INSERT INTO fish_records (species, grams, character_id, holder) VALUES ($1, $2, $3, $4)
         ON CONFLICT (species) DO UPDATE SET grams = EXCLUDED.grams, character_id = EXCLUDED.character_id,
           holder = EXCLUDED.holder, caught_at = NOW() WHERE fish_records.grams < EXCLUDED.grams RETURNING 1`,
        [species.key, hooked.grams, me, name.replace(/_/g, ' ')],
      );
      const isRecord = cityRecord.rowCount === 1;
      // Announced to everyone only when it beats someone's, or is a big one: not for every first catch.
      const announce = isRecord && (previous.rows.length > 0 || size === 2)
        ? `Récord de la ciudad: ${name.replace(/_/g, ' ')} pescó ${article(species.name)} ${species.name.toLowerCase()} de ${kilos(hooked.grams)}.`
        : '';
      return {
        itemName: known(key).name,
        level: levelFor(completed),
        cash,
        progress: news,
        species: species.name,
        weightG: hooked.grams,
        size: SIZE_NAMES[size],
        personalBest: best.rowCount === 1,
        cityRecord: isRecord,
        announce,
      };
    });
  }

  /// One transaction with the character locked: one job step at a time per person.
  private async locked(req: JobRequest, work: (client: PoolClient, characterId: string) => Promise<object>) {
    try {
      const who = await this.callers.require(req);
      return await this.db.withTransaction(async (client) => {
        await lockPockets(client, [who.id]);
        return { status: Status.OK, message: '', ...(await work(client, who.id)) };
      });
    } catch (err) {
      return refusal(err);
    }
  }

  private async takeRod(client: PoolClient, characterId: string, req: JobRequest) {
    this.requireAt(req, FISHING_SPOT, FISHING_RADIUS, 'Aquí no hay dónde pescar: ve al muelle');
    await equip(client, characterId, 'rod', 'Necesitas una caña: la venden en los 24/7');
  }

  private requireAt(req: JobRequest, place: Point, reach: number, message: string) {
    if (!req.at || !(distance(req.at, place) <= reach)) throw new Rejected(Status.VALIDATION_ERROR, message);
  }

  private async progress(client: PoolClient, characterId: string, job: string) {
    const res = await client.query<{ completed: number; resting: number }>(
      `SELECT completed, EXTRACT(EPOCH FROM (last_at + make_interval(secs => $3) - NOW())) * 1000 AS resting
       FROM job_progress WHERE character_id = $1 AND job = $2`,
      [characterId, job, FISH_COOLDOWN_SECONDS],
    );
    return { completed: res.rows[0]?.completed ?? 0, restingMs: Number(res.rows[0]?.resting ?? 0) };
  }

  private async advance(client: PoolClient, characterId: string, job: string, by = 1) {
    const res = await client.query<{ completed: number }>(
      `INSERT INTO job_progress (character_id, job, completed, last_at) VALUES ($1, $2, $3, NOW())
       ON CONFLICT (character_id, job)
       DO UPDATE SET completed = job_progress.completed + $3, last_at = NOW()
       RETURNING completed`,
      [characterId, job, by],
    );
    return res.rows[0].completed;
  }
}

const kilos = (grams: number) => `${(grams / 1000).toFixed(1).replace('.', ',')} kg`;
const article = (name: string) => (/^(Mojarra|Lisa|Corvina|Sierra)$/.test(name) ? 'una' : 'un');
