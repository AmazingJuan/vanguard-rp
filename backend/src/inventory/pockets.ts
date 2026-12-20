import { PoolClient, QueryResultRow } from 'pg';
import { Rejected } from '../common/rejected';
import { Status } from '../common/status';
import { BAG_SLOTS, fitsPocket, ItemType, itemType, slotsUsed } from './items';

/// The database, inside a transaction or not.
export interface Reader {
  query<T extends QueryResultRow>(text: string, params?: unknown[]): Promise<{ rows: T[] }>;
}

/// Changes to what a character carries. Lock the character first (lockPockets):
/// it is what keeps two requests from using or receiving the same thing.

export async function lockPockets(client: PoolClient, characterIds: string[]) {
  // Fixed order, so two people giving each other things never wait on each other.
  await client.query('SELECT 1 FROM characters WHERE id = ANY($1) ORDER BY id FOR NO KEY UPDATE', [characterIds]);
}

export function known(key: string): ItemType {
  const type = itemType(key);
  if (!type) throw new Rejected(Status.NOT_FOUND, 'Ese objeto no existe');
  return type;
}

const FULL = 'No te cabe más';
const NO_SLOTS = 'Tu mochila está llena';

/// Why one more of this cannot be carried, if there is a reason.
export async function refusalToAdd(db: Reader, characterId: string, key: string, full = FULL, noRoom = NO_SLOTS): Promise<string | undefined> {
  const type = known(key);
  const carried = await db.query<{ item: string; quantity: number }>(
    'SELECT item, quantity FROM inventory_items WHERE character_id = $1',
    [characterId],
  );
  const keys = carried.rows.map((r) => r.item);
  // Who carried more than fits before there were slots keeps it all, but takes no more kinds.
  if (!keys.includes(key) && slotsUsed([...keys, key]) > Math.max(BAG_SLOTS, slotsUsed(keys))) return noRoom;
  if (type.weapon && keys.some((k) => itemType(k)?.weapon?.long === type.weapon!.long)) {
    return `Solo se puede llevar un arma ${type.weapon.long ? 'larga' : 'corta'}`;
  }
  if (!fitsPocket(type) && (await heldBy(db, characterId))) return 'Necesitas las manos libres';
  if ((carried.rows.find((r) => r.item === key)?.quantity ?? 0) >= type.max) return full;
  return undefined;
}

export async function add(client: PoolClient, characterId: string, key: string, full = FULL, noRoom = NO_SLOTS) {
  const refusal = await refusalToAdd(client, characterId, key, full, noRoom);
  if (refusal) throw new Rejected(Status.VALIDATION_ERROR, refusal);
  await client.query(
    `INSERT INTO inventory_items (character_id, item, quantity) VALUES ($1, $2, 1)
     ON CONFLICT (character_id, item) DO UPDATE SET quantity = inventory_items.quantity + 1`,
    [characterId, key],
  );
  if (!fitsPocket(known(key))) await hold(client, characterId, key);
}

export async function remove(client: PoolClient, characterId: string, key: string, missing?: string) {
  const type = known(key);
  const res = await client.query<{ quantity: number }>(
    'SELECT quantity FROM inventory_items WHERE character_id = $1 AND item = $2',
    [characterId, key],
  );
  if (!res.rows[0]) throw new Rejected(Status.NOT_FOUND, missing ?? `No tienes ${type.name.toLowerCase()}`);
  await client.query(
    res.rows[0].quantity > 1
      ? 'UPDATE inventory_items SET quantity = quantity - 1 WHERE character_id = $1 AND item = $2'
      : 'DELETE FROM inventory_items WHERE character_id = $1 AND item = $2',
    [characterId, key],
  );
}

/// The thing in the hand, if any.
export async function heldBy(db: Reader, characterId: string): Promise<string | undefined> {
  const res = await db.query<{ item: string }>('SELECT item FROM held_items WHERE character_id = $1', [characterId]);
  return res.rows[0]?.item;
}

/// How what is in the hand looks; 0 with nothing in it.
export async function handModel(db: Reader, characterId: string): Promise<number> {
  return itemType((await heldBy(db, characterId)) ?? '')?.model ?? 0;
}

async function hold(client: PoolClient, characterId: string, key: string) {
  await client.query(
    `INSERT INTO held_items (character_id, item) VALUES ($1, $2)
     ON CONFLICT (character_id) DO UPDATE SET item = EXCLUDED.item`,
    [characterId, key],
  );
}

/// Takes something they carry to the hand, in place of what was there. Does nothing if it already is.
export async function equip(client: PoolClient, characterId: string, key: string, missing?: string) {
  const type = known(key);
  const has = await client.query('SELECT 1 FROM inventory_items WHERE character_id = $1 AND item = $2', [characterId, key]);
  if (!has.rows[0]) throw new Rejected(Status.NOT_FOUND, missing ?? `No tienes ${type.name.toLowerCase()}`);
  const held = await heldBy(client, characterId);
  if (held === key) return;
  if (held) requirePocket(held);
  await hold(client, characterId, key);
}

/// Takes something from the bag to the hand, or puts it back if it was already there.
export async function toggleHand(client: PoolClient, characterId: string, key: string) {
  if ((await heldBy(client, characterId)) !== key) return equip(client, characterId, key);
  await emptyHand(client, characterId);
}

/// Puts what is in the hand back in the bag, if there is anything.
export async function emptyHand(client: PoolClient, characterId: string) {
  const held = await heldBy(client, characterId);
  if (!held) return;
  requirePocket(held);
  await client.query('DELETE FROM held_items WHERE character_id = $1', [characterId]);
}

/// What is in the hand can go back to the bag.
function requirePocket(key: string) {
  const type = itemType(key);
  if (type && !fitsPocket(type)) {
    throw new Rejected(Status.VALIDATION_ERROR, `${type.name}: no cabe en la mochila, déjala antes en el suelo`);
  }
}
