import { PoolClient } from 'pg';
import { DatabaseService } from '../infrastructure/database.service';
import { Rejected } from '../common/rejected';
import { Status } from '../common/status';
import { SHOP_CAPACITY, SHOP_OPENING_STOCK, refilled } from './supply.rules';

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
