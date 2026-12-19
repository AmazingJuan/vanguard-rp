import { Injectable } from '@nestjs/common';
import { randomInt } from 'crypto';
import { PoolClient } from 'pg';
import { Caller, CallerService } from '../auth/caller.service';
import { Rejected, refusal } from '../common/rejected';
import { Status } from '../common/status';
import { lockBalances, reward } from '../economy/ledger';
import { record } from '../facts/facts';
import { DatabaseService } from '../infrastructure/database.service';
import { add, known, lockPockets } from '../inventory/pockets';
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
  catchFor,
  deliveryPay,
  distance,
  firstDestination,
  levelFor,
} from './job.rules';
import { skyAt } from '../world/clock.rules';

export interface JobRequest extends Caller {
  at?: Point;
}

interface Delivery {
  destination: string;
  x: number;
  y: number;
  z: number;
  pay: string;
  early: boolean;
  expired: boolean;
}

@Injectable()
export class JobService {
  constructor(
    private readonly db: DatabaseService,
    private readonly callers: CallerService,
  ) {}

  startDelivery(req: JobRequest) {
    return this.locked(req, async (client, me) => {
      this.requireAt(req, DEPOT, REACH, 'Tienes que estar en la central de reparto');
      const current = await this.delivery(client, me);
      if (current && !current.expired) throw new Rejected(Status.ALREADY_EXISTS, 'Ya llevas un paquete');
      if (current) await record(client, me, 'parcel_late', { at: req.at }); // the old one expired

      const freight = await client.query('SELECT 1 FROM freights WHERE character_id = $1', [me]);
      if (freight.rows.length) throw new Rejected(Status.VALIDATION_ERROR, 'Primero entrega o deja tu cargamento');

      const { completed } = await this.progress(client, me, 'delivery');
      const to = completed ? DESTINATIONS[randomInt(DESTINATIONS.length)] : firstDestination();
      const metres = distance(DEPOT, to);
      const pay = deliveryPay(metres, levelFor(completed));
      await client.query(
        `INSERT INTO deliveries (character_id, destination, x, y, z, pay, not_before)
         VALUES ($1, $2, $3, $4, $5, $6, NOW() + make_interval(secs => $7))
         ON CONFLICT (character_id) DO UPDATE SET destination = EXCLUDED.destination, x = EXCLUDED.x,
           y = EXCLUDED.y, z = EXCLUDED.z, pay = EXCLUDED.pay, started_at = NOW(), not_before = EXCLUDED.not_before`,
        [me, to.name, to.x, to.y, to.z, pay, metres / TOP_SPEED],
      );
      return { destination: to.name, position: { x: to.x, y: to.y, z: to.z }, pay };
    });
  }

  currentDelivery(req: JobRequest) {
    return this.locked(req, async (client, me) => {
      const current = await this.delivery(client, me);
      if (!current || current.expired) throw new Rejected(Status.NOT_FOUND, 'No llevas ningún paquete');
      const { destination, x, y, z, pay } = current;
      return { destination, position: { x, y, z }, pay: Number(pay) };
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

      await client.query('DELETE FROM deliveries WHERE character_id = $1', [me]);
      const completed = await this.advance(client, me, 'delivery');
      const progress = await record(client, me, 'delivery', { at: req.at });
      const paid = Number(current.pay);
      const { cash } = await reward(client, me, paid, 'job_delivery');
      return { paid, cash, level: levelFor(completed), progress };
    });
  }

  cancelDelivery(req: JobRequest) {
    return this.locked(req, async (client, me) => {
      await client.query('DELETE FROM deliveries WHERE character_id = $1', [me]);
      return { cash: (await lockBalances(client, me)).cash };
    });
  }

  fish(req: JobRequest) {
    return this.locked(req, async (client, me) => {
      this.requireAt(req, FISHING_SPOT, FISHING_RADIUS, 'Aquí no hay dónde pescar: ve al muelle');
      const rod = await client.query("SELECT 1 FROM inventory_items WHERE character_id = $1 AND item = 'rod'", [me]);
      if (!rod.rows.length) throw new Rejected(Status.NOT_FOUND, 'Necesitas una caña: la venden en los 24/7');

      const progress = await this.progress(client, me, 'fishing');
      if (progress.restingMs > 0) throw new Rejected(Status.TOO_MANY_ATTEMPTS, 'Espera a que se calme el agua');
      const caught = catchFor(randomInt(1000) / 1000, levelFor(progress.completed), skyAt().weather === 'rain');
      if (caught) await add(client, me, caught, 'La mochila está llena de pescado: ve a venderlo');
      const completed = await this.advance(client, me, 'fishing', caught ? 1 : 0);
      const news = caught ? await record(client, me, 'fish', { at: req.at }) : { notes: [] };
      const { cash } = await lockBalances(client, me);
      return { itemName: caught ? known(caught).name : '', level: levelFor(completed), cash, progress: news };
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

  private async delivery(client: PoolClient, characterId: string): Promise<Delivery | undefined> {
    const res = await client.query<Delivery>(
      `SELECT destination, x, y, z, pay, NOW() < not_before AS early,
              NOW() > started_at + make_interval(mins => $2) AS expired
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
