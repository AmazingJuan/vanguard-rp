import { PoolClient } from 'pg';
import { Rejected } from '../common/rejected';
import { Status } from '../common/status';
import { carriedWeapons, makeWeapon } from './armoury';
import { contentOf, Crate, crateKey, crateMinutes, crateOf, CRATES } from './crates.rules';
import { add, Reader, refusalToAdd, remove } from './pockets';
import { WEAPONS } from './weapons.rules';

/// How many things a crate has inside. `c` is its row in crates.
export const CRATE_COUNT = '(c.magazines + (SELECT COUNT(*) FROM crate_weapons w WHERE w.crate = c.item))::int';

export async function countOf(db: Reader, key: string): Promise<number> {
  const res = await db.query<{ count: number }>(`SELECT ${CRATE_COUNT} AS count FROM crates c WHERE c.item = $1`, [key]);
  return res.rows[0]?.count ?? 0;
}

/// A new crate, with its own number. Full, its weapons are made there and then. Returns its item key.
export async function makeCrate(client: PoolClient, type: string, full: boolean, createdBy: string) {
  const crate = CRATES[type];
  const res = await client.query<{ serial: string }>("SELECT nextval('crate_serial') AS serial");
  const key = crateKey(type, Number(res.rows[0].serial));
  const magazines = full && crate.holds === 'ammo' ? crate.capacity : 0;
  await client.query('INSERT INTO crates (item, magazines, created_by) VALUES ($1, $2, $3)', [key, magazines, createdBy]);
  const weapons: string[] = [];
  for (let i = 0; full && crate.holds === 'gun' && i < crate.capacity; i += 1) {
    const weapon = await makeWeapon(client, crate.kind, createdBy);
    await client.query('INSERT INTO crate_weapons (weapon, crate) VALUES ($1, $2)', [weapon, key]);
    weapons.push(weapon);
  }
  return { key, weapons };
}

export interface OpenCrate {
  key: string;
  type: Crate;
  count: number;
}

/// The crate lying there, locked: nobody else takes from it or carries it away meanwhile.
export async function openCrate(client: PoolClient, groundId: number): Promise<OpenCrate> {
  const res = await client.query<{ item: string }>(
    'SELECT item FROM ground_items WHERE id = $1 AND expires_at > NOW() FOR UPDATE',
    [groundId],
  );
  const key = res.rows[0]?.item;
  const type = key && crateOf(key);
  if (!type) throw new Rejected(Status.NOT_FOUND, 'La caja ya no está');
  return { key, type, count: await countOf(client, key) };
}

/// Using it starts its time on the ground again.
export function touchCrate(client: PoolClient, groundId: number, count: number) {
  return client.query('UPDATE ground_items SET expires_at = NOW() + make_interval(mins => $2) WHERE id = $1', [
    groundId,
    crateMinutes(count),
  ]);
}

const NOTHING_INSIDE = 'La caja está vacía';
const NO_ROOM = 'La caja está llena';
const magazineOf = (type: Crate) => WEAPONS[type.kind].magazine;

async function lastWeapon(client: PoolClient, key: string) {
  const res = await client.query<{ weapon: string }>(
    'SELECT weapon FROM crate_weapons WHERE crate = $1 ORDER BY position DESC LIMIT 1',
    [key],
  );
  return res.rows[0]?.weapon;
}

/// What of this crate's kind they carry.
async function carriedFor(client: PoolClient, characterId: string, type: Crate) {
  if (type.holds === 'gun') {
    return (await carriedWeapons(client, characterId)).filter((w) => w.type === WEAPONS[type.kind]).map((w) => w.item);
  }
  const res = await client.query<{ quantity: number }>(
    'SELECT quantity FROM inventory_items WHERE character_id = $1 AND item = $2',
    [characterId, magazineOf(type)],
  );
  return Array<string>(res.rows[0]?.quantity ?? 0).fill(magazineOf(type));
}

/// Everything its window shows, with the reason for whatever cannot be done.
export async function crateView(client: PoolClient, characterId: string, { key, type, count }: OpenCrate) {
  const carried = (await carriedFor(client, characterId, type)).length;
  const next = type.holds === 'gun' ? await lastWeapon(client, key) : magazineOf(type);
  const content = contentOf(type);
  return {
    name: type.name,
    model: content.model,
    count,
    capacity: type.capacity,
    carried,
    weapons: type.holds === 'gun',
    takeRefusal: count === 0 || !next ? NOTHING_INSIDE : ((await refusalToAdd(client, characterId, next)) ?? ''),
    putRefusal: carried === 0 ? `No llevas: ${content.name}` : count >= type.capacity ? NO_ROOM : '',
  };
}

const serialOf = (weapon: string) => weapon.slice(weapon.lastIndexOf(':') + 1);

/// Takes out as many as asked for, or as many as there are and fit. Says what came out.
export async function takeOut(client: PoolClient, characterId: string, { key, type, count }: OpenCrate, quantity: number) {
  if (count === 0) throw new Rejected(Status.VALIDATION_ERROR, NOTHING_INSIDE);
  const { name } = contentOf(type);
  if (type.holds === 'gun') {
    const weapon = (await lastWeapon(client, key))!;
    await add(client, characterId, weapon);
    await client.query('DELETE FROM crate_weapons WHERE weapon = $1', [weapon]);
    return { moved: 1, message: `Sacaste: ${name} (${serialOf(weapon)})` };
  }
  let moved = 0;
  while (moved < Math.min(quantity, count)) {
    // The first one says why not; after it, whatever fitted is enough.
    if (moved > 0 && (await refusalToAdd(client, characterId, magazineOf(type)))) break;
    await add(client, characterId, magazineOf(type));
    moved += 1;
  }
  await client.query('UPDATE crates SET magazines = magazines - $2 WHERE item = $1', [key, moved]);
  return { moved, message: `Sacaste: ${name} x${moved}` };
}

/// Puts in what they carry of its kind: as many as asked for, all of them with 0, while there is room.
export async function putIn(client: PoolClient, characterId: string, { key, type, count }: OpenCrate, quantity: number) {
  const { name } = contentOf(type);
  const carried = await carriedFor(client, characterId, type);
  if (carried.length === 0) throw new Rejected(Status.VALIDATION_ERROR, `No llevas: ${name}`);
  const moved = Math.min(quantity || carried.length, carried.length, type.capacity - count);
  if (moved <= 0) throw new Rejected(Status.VALIDATION_ERROR, NO_ROOM);
  for (const item of carried.slice(0, moved)) {
    await remove(client, characterId, item);
    if (type.holds === 'gun') await client.query('INSERT INTO crate_weapons (weapon, crate) VALUES ($1, $2)', [item, key]);
  }
  if (type.holds === 'ammo') await client.query('UPDATE crates SET magazines = magazines + $2 WHERE item = $1', [key, moved]);
  return { moved, message: type.holds === 'gun' ? `Guardaste: ${name} (${serialOf(carried[0])})` : `Guardaste: ${name} x${moved}` };
}
