import { PoolClient } from 'pg';
import { DatabaseService } from '../infrastructure/database.service';
import { Rejected } from '../common/rejected';
import { Status } from '../common/status';
import { shopOf } from '../inventory/items';
import {
  FOOD,
  FREIGHT_MINUTES,
  MIN_LOAD,
  SHOP_CAPACITY,
  SHOP_OPENING_STOCK,
  loadFor,
  refilled,
} from './supply.rules';

/// Changes to a shop's shelves. Call inside a transaction, after locking the character.

/// Locks the shop's row and returns what it has right now.
async function lockShop(client: PoolClient, doorId: number) {
  await client.query(
    'INSERT INTO shop_stock (door_id, units) VALUES ($1, $2) ON CONFLICT DO NOTHING',
    [doorId, SHOP_OPENING_STOCK],
  );
  const res = await client.query<{ units: number; elapsed: string }>(
    `SELECT units, EXTRACT(EPOCH FROM NOW() - updated_at) AS elapsed
     FROM shop_stock WHERE door_id = $1 FOR UPDATE`,
    [doorId],
  );
  return refilled({ units: res.rows[0].units, elapsed: Math.max(0, Number(res.rows[0].elapsed)) });
}

async function save(client: PoolClient, doorId: number, units: number, used: number) {
  await client.query(
    'UPDATE shop_stock SET units = $2, updated_at = updated_at + make_interval(secs => $3) WHERE door_id = $1',
    [doorId, units, used],
  );
}

export async function takeFood(client: PoolClient, doorId: number) {
  const { units, used } = await lockShop(client, doorId);
  if (units < 1) throw new Rejected(Status.VALIDATION_ERROR, 'No queda comida: hace falta un reparto');
  await save(client, doorId, units - 1, used);
}

export async function stockShop(client: PoolClient, doorId: number, amount: number) {
  const { units, used } = await lockShop(client, doorId);
  await save(client, doorId, Math.max(units, Math.min(SHOP_CAPACITY, units + amount)), used);
}

/// What the shelves hold right now, without changing anything.
export async function foodAt(db: DatabaseService, doorId: number): Promise<number> {
  const res = await db.query<{ units: number; elapsed: string }>(
    'SELECT units, EXTRACT(EPOCH FROM NOW() - updated_at) AS elapsed FROM shop_stock WHERE door_id = $1',
    [doorId],
  );
  if (!res.rows[0]) return SHOP_OPENING_STOCK;
  return refilled({ units: res.rows[0].units, elapsed: Math.max(0, Number(res.rows[0].elapsed)) }).units;
}

/// The food shop with most room on its shelves, counting what is already on the
/// way; nothing when every one is full enough.
export async function neediestShop(db: Pick<DatabaseService, 'query'>) {
  const res = await db.query<{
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
        r.units === null ? SHOP_OPENING_STOCK : refilled({ units: r.units, elapsed: Number(r.elapsed) }).units;
      return {
        id: r.id,
        name: r.name,
        position: { x: r.out_x, y: r.out_y, z: r.out_z },
        units: Math.min(SHOP_CAPACITY, shelves + Number(r.coming)),
      };
    })
    .sort((a, b) => a.units - b.units);
  return shops[0] && loadFor(shops[0].units) >= MIN_LOAD ? shops[0] : undefined;
}
