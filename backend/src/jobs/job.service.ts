import { Injectable } from '@nestjs/common';
import { randomInt } from 'crypto';
import { PoolClient } from 'pg';
import { Caller, CallerService } from '../auth/caller.service';
import { Rejected, refusal } from '../common/rejected';
import { Status } from '../common/status';
import { lockBalances, reward } from '../economy/ledger';
import { record } from '../facts/facts';
import { levelFor as playerLevel } from '../facts/level.rules';
import { DatabaseService } from '../infrastructure/database.service';
import { add, known, lockPockets } from '../inventory/pockets';
import { skyAt } from '../world/clock.rules';
import {
  KIND_NAME,
  Offer,
  ParcelKind,
  Stop,
  conditionAfter,
  conditionFactor,
  offersFor,
  pathMetres,
  phraseFor,
  rushNow,
  rushSeconds,
  secondsLeftInSlot,
  slotIsValid,
  slotOf,
  tipFor,
} from './delivery.rules';
import {
  DELIVERY_MINUTES,
  DEPOT,
  DESTINATIONS,
  FISHING_RADIUS,
  FISHING_SPOT,
  FISH_COOLDOWN_SECONDS,
  Point,
  REACH,
  TOP_SPEED,
  deliveryPay,
  distance,
  firstDestination,
  levelFor,
} from './job.rules';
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
  offer?: number;
  slot?: number | string;
  condition?: number;
  won?: boolean;
  durationMs?: number;
}

interface Delivery {
  destination: string;
  x: number;
  y: number;
  z: number;
  pay: string;
  early: boolean;
  expired: boolean;
  kind: ParcelKind;
  stops: Stop[];
  leg: number;
  legs: number;
  rush_seconds: number;
  rush_left: string | null;
  condition: number;
  seconds: string;
  metres: number;
}

const view = (d: Delivery) => ({
  destination: d.destination,
  position: { x: d.x, y: d.y, z: d.z },
  pay: Number(d.pay),
  kind: d.kind,
  leg: d.leg,
  legs: d.legs,
  rushSecondsLeft: Math.max(0, Math.floor(Number(d.rush_left ?? 0))),
  rush: d.kind === 'urgent' ? rushNow(Number(d.pay), Number(d.rush_left ?? 0), d.rush_seconds) : 0,
  condition: d.condition,
});

@Injectable()
export class JobService {
  constructor(
    private readonly db: DatabaseService,
    private readonly callers: CallerService,
  ) {}

  /// Three offers, the same however many times they are asked for within the slot.
  offers(req: JobRequest) {
    return this.locked(req, async (client, me) => {
      this.requireAt(req, DEPOT, REACH, 'Tienes que estar en la central de reparto');
      const { completed, level } = await this.standing(client, me);
      const slot = slotOf();
      if (!completed) return { slot, secondsLeft: secondsLeftInSlot(), offers: [], simple: true };
      return {
        slot,
        secondsLeft: secondsLeftInSlot(),
        simple: false,
        offers: offersFor(me, slot, level, levelFor(completed)).map(offerView),
      };
    });
  }

  startDelivery(req: JobRequest) {
    return this.locked(req, async (client, me) => {
      this.requireAt(req, DEPOT, REACH, 'Tienes que estar en la central de reparto');
      const current = await this.delivery(client, me);
      if (current && !current.expired) throw new Rejected(Status.ALREADY_EXISTS, 'Ya llevas un paquete');
      if (current) await record(client, me, 'parcel_late', { at: req.at }); // the old one expired

      const freight = await client.query('SELECT 1 FROM freights WHERE character_id = $1', [me]);
      if (freight.rows.length) throw new Rejected(Status.VALIDATION_ERROR, 'Primero entrega o deja tu cargamento');

      const { completed, level } = await this.standing(client, me);
      const jobLevel = levelFor(completed);
      let offer: Offer;
      const wanted = Number(req.offer ?? 0);
      if (!completed || !wanted) {
        // Someone's first parcel, or no choice made: a normal one, to the nearest address when it is the first.
        const to = completed ? randomPlace() : firstDestination();
        const stop = { name: to.name, x: to.x, y: to.y, z: to.z };
        offer = { kind: 'normal', stops: [stop], metres: pathMetres([stop]), pay: deliveryPay(distance(DEPOT, to), jobLevel) };
      } else {
        const slot = Number(req.slot ?? slotOf());
        if (!slotIsValid(slot)) throw new Rejected(Status.VALIDATION_ERROR, 'Esos pedidos ya cambiaron: mira los nuevos');
        const offers = offersFor(me, slot, level, jobLevel);
        if (!Number.isInteger(wanted) || wanted < 1 || wanted > offers.length) {
          throw new Rejected(Status.VALIDATION_ERROR, 'Ese pedido no existe');
        }
        offer = offers[wanted - 1];
      }

      const [first, ...rest] = offer.stops;
      const legMetres = distance(DEPOT, first);
      const total = offer.kind === 'urgent' ? rushSeconds(offer.metres) : 0;
      await client.query(
        `INSERT INTO deliveries (character_id, destination, x, y, z, pay, not_before, kind, stops, leg, legs,
                                 rush_until, rush_seconds, condition, order_started_at, metres)
         VALUES ($1, $2, $3, $4, $5, $6, NOW() + make_interval(secs => $7), $8, $9, 1, $10,
                 CASE WHEN $11 > 0 THEN NOW() + make_interval(secs => $11) END, $11, 100, NOW(), $12)
         ON CONFLICT (character_id) DO UPDATE SET destination = EXCLUDED.destination, x = EXCLUDED.x,
           y = EXCLUDED.y, z = EXCLUDED.z, pay = EXCLUDED.pay, started_at = NOW(), not_before = EXCLUDED.not_before,
           kind = EXCLUDED.kind, stops = EXCLUDED.stops, leg = 1, legs = EXCLUDED.legs,
           rush_until = EXCLUDED.rush_until, rush_seconds = EXCLUDED.rush_seconds, condition = 100,
           order_started_at = NOW(), metres = EXCLUDED.metres`,
        [me, first.name, first.x, first.y, first.z, offer.pay, legMetres / TOP_SPEED, offer.kind, JSON.stringify(rest),
         offer.stops.length, total, offer.metres],
      );
      const fresh = (await this.delivery(client, me))!;
      return view(fresh);
    });
  }

  currentDelivery(req: JobRequest) {
    return this.locked(req, async (client, me) => {
      const current = await this.delivery(client, me);
      if (!current || current.expired) throw new Rejected(Status.NOT_FOUND, 'No llevas ningún paquete');
      return view(current);
    });
  }

  finishDelivery(req: JobRequest) {
    return this.locked(req, async (client, me) => {
      const current = await this.delivery(client, me);
      if (!current) throw new Rejected(Status.NOT_FOUND, 'No llevas ningún paquete');
      if (current.expired) {
        await client.query('DELETE FROM deliveries WHERE character_id = $1', [me]);
        await record(client, me, 'parcel_late', { at: req.at });
        return { status: Status.VALIDATION_ERROR, message: 'Tardaste demasiado: el pedido se canceló' };
      }
      this.requireAt(req, current, REACH, 'No es aquí');
      if (current.early) throw new Rejected(Status.VALIDATION_ERROR, 'Llegaste imposiblemente rápido');

      // Only a fragile parcel's state matters, and it can only get worse than what was reported before.
      const condition =
        current.kind === 'fragile' ? conditionAfter(current.condition, Number(req.condition ?? 0)) : current.condition;

      if (current.stops.length) {
        // A route: on to the next stop, nothing paid yet.
        const [next, ...rest] = current.stops;
        await client.query(
          `UPDATE deliveries SET destination = $2, x = $3, y = $4, z = $5, stops = $6, leg = leg + 1,
             started_at = NOW(), not_before = NOW() + make_interval(secs => $7), condition = $8
           WHERE character_id = $1`,
          [me, next.name, next.x, next.y, next.z, JSON.stringify(rest), distance(current, next) / TOP_SPEED, condition],
        );
        return { paid: 0, more: true, destination: next.name, position: { x: next.x, y: next.y, z: next.z }, condition,
          cash: (await lockBalances(client, me)).cash };
      }

      await client.query('DELETE FROM deliveries WHERE character_id = $1', [me]);
      const completed = await this.advance(client, me, 'delivery');
      const progress = await record(client, me, 'delivery', { at: req.at });
      const sky = skyAt();
      const pay = Math.round(Number(current.pay) * conditionFactor(condition));
      const rush = current.kind === 'urgent' ? rushNow(pay, Number(current.rush_left ?? 0), current.rush_seconds) : 0;
      const seconds = Number(current.seconds);
      const tip = tipFor({ pay, seconds, metres: current.metres, condition, weather: sky.weather });
      const paid = pay + rush + tip;
      const { cash } = await reward(client, me, paid, 'job_delivery');
      const phrase = phraseFor({ condition, seconds, metres: current.metres, weather: sky.weather, seed: `${me}:${completed}` });
      return { paid, cash, level: levelFor(completed), progress, tip, rush, condition, phrase };
    });
  }

  /// Knocks along the way. What is stored can only go down.
  reportCondition(req: JobRequest) {
    return this.locked(req, async (client, me) => {
      const current = await this.delivery(client, me);
      if (!current || current.expired) throw new Rejected(Status.NOT_FOUND, 'No llevas ningún paquete');
      const condition = conditionAfter(current.condition, Number(req.condition ?? 0));
      await client.query('UPDATE deliveries SET condition = $2 WHERE character_id = $1', [me, condition]);
      return view({ ...current, condition });
    });
  }

  cancelDelivery(req: JobRequest) {
    return this.locked(req, async (client, me) => {
      await client.query('DELETE FROM deliveries WHERE character_id = $1', [me]);
      return { cash: (await lockBalances(client, me)).cash };
    });
  }

  /// Something bit. What is on the hook is decided here and kept; the person is told how hard
  /// the fight is and nothing about what it is until they land it.
  hook(req: JobRequest) {
    return this.locked(req, async (client, me) => {
      this.requireAt(req, FISHING_SPOT, FISHING_RADIUS, 'Aquí no hay dónde pescar: ve al muelle');
      const rod = await client.query("SELECT 1 FROM inventory_items WHERE character_id = $1 AND item = 'rod'", [me]);
      if (!rod.rows.length) throw new Rejected(Status.NOT_FOUND, 'Necesitas una caña: la venden en los 24/7');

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
      await add(client, me, key, 'La mochila está llena de pescado: ve a venderlo');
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

  private requireAt(req: JobRequest, place: Point, reach: number, message: string) {
    if (!req.at || !(distance(req.at, place) <= reach)) throw new Rejected(Status.VALIDATION_ERROR, message);
  }

  private async standing(client: PoolClient, characterId: string) {
    const [done, xp] = await Promise.all([
      this.progress(client, characterId, 'delivery'),
      client.query<{ xp: number }>('SELECT xp FROM characters WHERE id = $1', [characterId]),
    ]);
    return { completed: done.completed, level: playerLevel(xp.rows[0].xp) };
  }

  private async delivery(client: PoolClient, characterId: string): Promise<Delivery | undefined> {
    const res = await client.query<Delivery>(
      `SELECT destination, x, y, z, pay, NOW() < not_before AS early,
              NOW() > started_at + make_interval(mins => $2) AS expired,
              kind, stops, leg, legs, rush_seconds, condition, metres,
              EXTRACT(EPOCH FROM rush_until - NOW()) AS rush_left,
              EXTRACT(EPOCH FROM NOW() - order_started_at) AS seconds
       FROM deliveries WHERE character_id = $1`,
      [characterId, DELIVERY_MINUTES],
    );
    return res.rows[0];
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

const offerView = (o: Offer) => ({
  kind: o.kind,
  kindName: KIND_NAME[o.kind],
  stops: o.stops.map((s) => s.name),
  destination: o.stops[0].name,
  position: { x: o.stops[0].x, y: o.stops[0].y, z: o.stops[0].z },
  metres: Math.round(o.metres),
  pay: o.pay,
});

const kilos = (grams: number) => `${(grams / 1000).toFixed(1).replace('.', ',')} kg`;
const article = (name: string) => (/^(Mojarra|Lisa|Corvina|Sierra)$/.test(name) ? 'una' : 'un');

const randomPlace = () => DESTINATIONS[randomInt(DESTINATIONS.length)];
