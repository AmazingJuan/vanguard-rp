import { Injectable } from '@nestjs/common';
import { PoolClient } from 'pg';
import { Caller, CallerService } from '../auth/caller.service';
import { Rejected, refusal } from '../common/rejected';
import { Status } from '../common/status';
import { lockBalances, reward } from '../economy/ledger';
import { record } from '../facts/facts';
import { DatabaseService } from '../infrastructure/database.service';
import { shopOf } from '../inventory/items';
import { lockPockets } from '../inventory/pockets';
import { Point, REACH, distance, levelFor } from '../jobs/job.rules';
import { stockShop } from './stock';
import {
  FOOD,
  FREIGHT_MINUTES,
  FREIGHT_REACH,
  HARVEST_COOLDOWN_SECONDS,
  HARVEST_PAY,
  MIN_LOAD,
  SHOP_CAPACITY,
  SHOP_OPENING_STOCK,
  TRUCK_SPEED,
  WAREHOUSE,
  WAREHOUSE_CAPACITY,
  freightPay,
  loadFor,
  refilled,
} from './supply.rules';

export interface SupplyRequest extends Caller {
  at?: Point;
}

interface Freight {
  door_id: number;
  units: number;
  packed: number;
  pay: string;
  name: string;
  out_x: number;
  out_y: number;
  out_z: number;
  early: boolean;
  expired: boolean;
}

@Injectable()
export class SupplyService {
  constructor(
    private readonly db: DatabaseService,
    private readonly callers: CallerService,
  ) {}

  harvest(req: SupplyRequest) {
    return this.locked(req, async (client, me) => {
      this.requireAt(req, WAREHOUSE, REACH, 'Tienes que estar en el almacén de alimentos');
      const rest = await client.query(
        `SELECT 1 FROM job_progress WHERE character_id = $1 AND job = 'packing'
         AND last_at > NOW() - make_interval(secs => $2)`,
        [me, HARVEST_COOLDOWN_SECONDS],
      );
      if (rest.rows.length) throw new Rejected(Status.TOO_MANY_ATTEMPTS, 'Aún estás cerrando la caja anterior');
      const packed = await client.query<{ stock: number }>(
        'UPDATE warehouse SET stock = stock + 1 WHERE id = 1 AND stock < $1 RETURNING stock',
        [WAREHOUSE_CAPACITY],
      );
      if (!packed.rows[0]) {
        throw new Rejected(Status.VALIDATION_ERROR, 'El almacén está lleno: hace falta llevar cajas a las tiendas');
      }
      await this.advance(client, me, 'packing');
      const progress = await record(client, me, 'packing', { at: req.at });
      const { cash } = await reward(client, me, HARVEST_PAY, 'job_packing');
      return { paid: HARVEST_PAY, cash, stock: packed.rows[0].stock, progress };
    });
  }

  startFreight(req: SupplyRequest) {
    return this.locked(req, async (client, me) => {
      this.requireAt(req, WAREHOUSE, REACH, 'Tienes que estar en el almacén de alimentos');
      const current = await this.freight(client, me);
      if (current && !current.expired) throw new Rejected(Status.ALREADY_EXISTS, 'Ya llevas un cargamento');
      const parcel = await client.query('SELECT 1 FROM deliveries WHERE character_id = $1', [me]);
      if (parcel.rows.length) throw new Rejected(Status.VALIDATION_ERROR, 'Primero entrega o devuelve tu paquete');

      const shop = await this.neediestShop(client);
      const units = loadFor(shop.units);
      const store = await client.query<{ stock: number }>('SELECT stock FROM warehouse WHERE id = 1 FOR UPDATE');
      const packed = Math.min(units, store.rows[0].stock);
      await client.query('UPDATE warehouse SET stock = stock - $1 WHERE id = 1', [packed]);

      const metres = distance(WAREHOUSE, shop.position);
      const pay = freightPay(metres, packed, units);
      await client.query(
        `INSERT INTO freights (character_id, door_id, units, packed, pay, not_before)
         VALUES ($1, $2, $3, $4, $5, NOW() + make_interval(secs => $6))
         ON CONFLICT (character_id) DO UPDATE SET door_id = EXCLUDED.door_id, units = EXCLUDED.units,
           packed = EXCLUDED.packed, pay = EXCLUDED.pay, started_at = NOW(), not_before = EXCLUDED.not_before`,
        [me, shop.id, units, packed, pay, metres / TRUCK_SPEED],
      );
      return { destination: shop.name, position: shop.position, pay, units };
    });
  }

  currentFreight(req: SupplyRequest) {
    return this.locked(req, async (client, me) => {
      const f = await this.freight(client, me);
      if (!f || f.expired) throw new Rejected(Status.NOT_FOUND, 'No llevas ningún cargamento');
      return {
        destination: f.name,
        position: { x: f.out_x, y: f.out_y, z: f.out_z },
        pay: Number(f.pay),
        units: f.units,
      };
    });
  }

  finishFreight(req: SupplyRequest) {
    return this.locked(req, async (client, me) => {
      const f = await this.freight(client, me);
      if (!f) throw new Rejected(Status.NOT_FOUND, 'No llevas ningún cargamento');
      if (f.expired) {
        await client.query('DELETE FROM freights WHERE character_id = $1', [me]);
        return { status: Status.VALIDATION_ERROR, message: 'Tardaste demasiado: la comida se echó a perder' };
      }
      this.requireAt(req, { x: f.out_x, y: f.out_y, z: f.out_z }, FREIGHT_REACH, 'No es aquí');
      if (f.early) throw new Rejected(Status.VALIDATION_ERROR, 'Llegaste imposiblemente rápido');

      await client.query('DELETE FROM freights WHERE character_id = $1', [me]);
      await stockShop(client, f.door_id, f.units);
      const completed = await this.advance(client, me, 'freight');
      const progress = await record(client, me, 'freight', { at: req.at });
      const paid = Number(f.pay);
      const { cash } = await reward(client, me, paid, 'job_freight');
      return { paid, cash, level: levelFor(completed), progress };
    });
  }

  cancelFreight(req: SupplyRequest) {
    return this.locked(req, async (client, me) => {
      const res = await client.query<{ packed: number }>(
        'DELETE FROM freights WHERE character_id = $1 RETURNING packed',
        [me],
      );
      if (res.rows[0]) {
        await client.query('UPDATE warehouse SET stock = LEAST($2, stock + $1) WHERE id = 1', [
          res.rows[0].packed,
          WAREHOUSE_CAPACITY,
        ]);
      }
      return { cash: (await lockBalances(client, me)).cash };
    });
  }

  /// The shop with most room on its shelves, counting what is already on the way.
  private async neediestShop(client: PoolClient) {
    const res = await client.query<{
      id: number; name: string; interior_name: string; out_x: number; out_y: number; out_z: number;
      units: number | null; elapsed: string | null; coming: string;
    }>(
      `SELECT d.id, d.name, d.interior_name, d.out_x, d.out_y, d.out_z, s.units,
              EXTRACT(EPOCH FROM NOW() - s.updated_at) AS elapsed,
              (SELECT COALESCE(SUM(f.units), 0) FROM freights f
                 WHERE f.door_id = d.id AND f.started_at > NOW() - make_interval(mins => $1)) AS coming
       FROM doors d LEFT JOIN shop_stock s ON s.door_id = d.id ORDER BY d.id`,
      [FREIGHT_MINUTES],
    );
    const shops = res.rows
      .filter((r) => Object.keys(shopOf(r.interior_name)?.sells ?? {}).some((item) => FOOD.includes(item)))
      .map((r) => {
        const shelves =
          r.units === null
            ? SHOP_OPENING_STOCK
            : refilled({ units: r.units, elapsed: Number(r.elapsed) }).units;
        return {
          id: r.id,
          name: r.name,
          position: { x: r.out_x, y: r.out_y, z: r.out_z },
          units: Math.min(SHOP_CAPACITY, shelves + Number(r.coming)),
        };
      })
      .sort((a, b) => a.units - b.units);
    if (!shops[0] || loadFor(shops[0].units) < MIN_LOAD) {
      throw new Rejected(Status.NOT_FOUND, 'Las tiendas están llenas: vuelve más tarde');
    }
    return shops[0];
  }

  private async freight(client: PoolClient, characterId: string): Promise<Freight | undefined> {
    const res = await client.query<Freight>(
      `SELECT f.door_id, f.units, f.packed, f.pay, d.name, d.out_x, d.out_y, d.out_z,
              NOW() < f.not_before AS early,
              NOW() > f.started_at + make_interval(mins => $2) AS expired
       FROM freights f JOIN doors d ON d.id = f.door_id WHERE f.character_id = $1`,
      [characterId, FREIGHT_MINUTES],
    );
    return res.rows[0];
  }

  private async advance(client: PoolClient, characterId: string, job: string) {
    const res = await client.query<{ completed: number }>(
      `INSERT INTO job_progress (character_id, job, completed, last_at) VALUES ($1, $2, 1, NOW())
       ON CONFLICT (character_id, job)
       DO UPDATE SET completed = job_progress.completed + 1, last_at = NOW()
       RETURNING completed`,
      [characterId, job],
    );
    return res.rows[0].completed;
  }

  /// One transaction with the character locked: one job step at a time per person.
  private async locked(req: SupplyRequest, work: (client: PoolClient, characterId: string) => Promise<object>) {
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

  private requireAt(req: SupplyRequest, place: Point, reach: number, message: string) {
    if (!req.at || !(distance(req.at, place) <= reach)) throw new Rejected(Status.VALIDATION_ERROR, message);
  }
}
