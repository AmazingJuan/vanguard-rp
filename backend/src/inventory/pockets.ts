import { PoolClient } from 'pg';
import { Rejected } from '../common/rejected';
import { Status } from '../common/status';
import { ItemType, itemType } from './items';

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

export async function add(client: PoolClient, characterId: string, key: string, full = 'No te cabe más') {
  const type = known(key);
  const res = await client.query(
    `INSERT INTO inventory_items (character_id, item, quantity) VALUES ($1, $2, 1)
     ON CONFLICT (character_id, item) DO UPDATE SET quantity = inventory_items.quantity + 1
     WHERE inventory_items.quantity < $3`,
    [characterId, key, type.max],
  );
  if (res.rowCount === 0) throw new Rejected(Status.VALIDATION_ERROR, full);
}

export async function remove(client: PoolClient, characterId: string, key: string) {
  const type = known(key);
  const res = await client.query<{ quantity: number }>(
    'SELECT quantity FROM inventory_items WHERE character_id = $1 AND item = $2',
    [characterId, key],
  );
  if (!res.rows[0]) throw new Rejected(Status.NOT_FOUND, `No tienes ${type.name.toLowerCase()}`);
  await client.query(
    res.rows[0].quantity > 1
      ? 'UPDATE inventory_items SET quantity = quantity - 1 WHERE character_id = $1 AND item = $2'
      : 'DELETE FROM inventory_items WHERE character_id = $1 AND item = $2',
    [characterId, key],
  );
}
