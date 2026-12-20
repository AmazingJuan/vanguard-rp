import { PoolClient } from 'pg';
import { Rejected } from '../common/rejected';
import { Status } from '../common/status';
import { emptyHand, Reader, remove } from './pockets';
import { Magazine, MAGAZINES, Weapon, weaponKey, weaponOf, WEAPONS } from './weapons.rules';

/// What the game saw left in a weapon, and how many magazines had gone in it by then.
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
  spare: number; // magazines for it in the bag
}

export async function carriedWeapons(db: Reader, characterId: string): Promise<Carried[]> {
  const res = await db.query<{ item: string; rounds: number; loads: number }>(
    `SELECT w.item, w.rounds, w.loads FROM inventory_items i JOIN weapons w ON w.item = i.item
     WHERE i.character_id = $1 ORDER BY w.item`,
    [characterId],
  );
  const magazines = await db.query<{ item: string; quantity: number }>(
    "SELECT item, quantity FROM inventory_items WHERE character_id = $1 AND item LIKE 'mag\\_%'",
    [characterId],
  );
  return res.rows.flatMap((r) => {
    const type = weaponOf(r.item);
    const spare = magazines.rows.find((m) => m.item === type?.magazine)?.quantity ?? 0;
    return type ? [{ ...r, type, spare }] : [];
  });
}

/// The game has the bullets of the magazines in the bag too, and goes on to the next one by itself: the count of loads
/// says how many it has used. Bullets only ever go down this way, and only in what they carry.
export async function saveRounds(client: PoolClient, characterId: string, left: RoundsLeft[]) {
  if (!left.length) return;
  const carried = await carriedWeapons(client, characterId);
  for (const { item, rounds, loads } of left) {
    const weapon = carried.find((w) => w.item === item);
    if (!weapon || rounds < 0 || loads < weapon.loads) continue;
    const used = loads - weapon.loads;
    if (rounds > (used ? MAGAZINES[weapon.type.magazine].rounds : weapon.rounds)) continue;
    const taken = Math.min(used, weapon.spare);
    if (taken) await takeMagazines(client, characterId, weapon.type.magazine, taken);
    // One that was no longer in the bag had no bullets to give.
    await client.query('UPDATE weapons SET rounds = $2, loads = $3 WHERE item = $1', [item, taken < used ? 0 : rounds, loads]);
  }
}

async function takeMagazines(client: PoolClient, characterId: string, magazine: string, count: number) {
  for (let i = 0; i < count; i += 1) await remove(client, characterId, magazine);
}

/// An empty weapon takes a magazine as soon as there is one.
export async function loadEmpty(client: PoolClient, characterId: string) {
  for (const weapon of await carriedWeapons(client, characterId)) {
    if (weapon.rounds === 0 && weapon.spare > 0) await load(client, characterId, weapon);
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

async function load(client: PoolClient, characterId: string, weapon: Carried) {
  const magazine = MAGAZINES[weapon.type.magazine];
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
