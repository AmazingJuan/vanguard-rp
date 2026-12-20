import { PoolClient } from 'pg';
import { Rejected } from '../common/rejected';
import { Status } from '../common/status';
import { emptyHand, Reader, remove } from './pockets';
import { capacityOf, Magazine, MAGAZINES, Weapon, weaponKey, weaponOf, WEAPONS } from './weapons.rules';

/// What the game saw left in a weapon, and how many magazines it knew of.
export interface RoundsLeft {
  item: string;
  rounds: number;
  loads: number;
}

interface Carried {
  item: string;
  rounds: number;
  loads: number;
  type: Weapon;
}

export async function carriedWeapons(db: Reader, characterId: string): Promise<Carried[]> {
  const res = await db.query<{ item: string; rounds: number; loads: number }>(
    `SELECT w.item, w.rounds, w.loads FROM inventory_items i JOIN weapons w ON w.item = i.item
     WHERE i.character_id = $1 ORDER BY w.item`,
    [characterId],
  );
  return res.rows.flatMap((r) => {
    const type = weaponOf(r.item);
    return type ? [{ ...r, type }] : [];
  });
}

/// Bullets only ever go down this way, and only in what they carry.
export async function saveRounds(client: PoolClient, characterId: string, left: RoundsLeft[]) {
  for (const { item, rounds, loads } of left) {
    await client.query(
      `UPDATE weapons SET rounds = $3 WHERE item = $2 AND loads = $4 AND rounds > $3 AND $3 >= 0
         AND EXISTS (SELECT 1 FROM inventory_items WHERE character_id = $1 AND item = $2)`,
      [characterId, item, rounds, loads],
    );
  }
}

/// Takes a weapon out, with a magazine in if it was empty. It takes the place of what was in the hand.
export async function draw(client: PoolClient, characterId: string, key: string) {
  const weapon = (await carriedWeapons(client, characterId)).find((w) => w.item === key);
  if (!weapon) throw new Rejected(Status.NOT_FOUND, 'Ya no llevas esa arma');
  await emptyHand(client, characterId);
  if (weapon.rounds === 0) await load(client, characterId, weapon);
  return weapon.type.name;
}

/// Puts a magazine in the weapon it is for, and says which one that was.
export async function useMagazine(client: PoolClient, characterId: string, key: string) {
  const weapon = (await carriedWeapons(client, characterId)).find((w) => w.type.magazine === key);
  if (!weapon) throw new Rejected(Status.VALIDATION_ERROR, 'No llevas un arma para eso');
  await load(client, characterId, weapon);
  return weapon.type.name;
}

async function load(client: PoolClient, characterId: string, weapon: Carried) {
  const magazine = MAGAZINES[weapon.type.magazine];
  if (weapon.rounds + magazine.rounds > capacityOf(weapon.type)) {
    throw new Rejected(Status.VALIDATION_ERROR, 'No le caben más balas');
  }
  await remove(client, characterId, weapon.type.magazine, missing(magazine));
  await client.query('UPDATE weapons SET rounds = rounds + $2, loads = loads + 1 WHERE item = $1', [
    weapon.item,
    magazine.rounds,
  ]);
}

const missing = (magazine: Magazine) => `Sin balas. Te falta: ${magazine.name}`;

/// A new weapon, empty and with the next serial number. Returns its item key.
export async function makeWeapon(client: PoolClient, kind: string, createdBy: string): Promise<string> {
  if (!Object.hasOwn(WEAPONS, kind)) throw new Rejected(Status.NOT_FOUND, 'Esa arma no existe');
  const res = await client.query<{ serial: string }>("SELECT nextval('weapon_serial') AS serial");
  const key = weaponKey(kind, Number(res.rows[0].serial));
  await client.query('INSERT INTO weapons (item, created_by) VALUES ($1, $2)', [key, createdBy]);
  return key;
}
