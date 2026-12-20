import { MAGAZINES, WEAPONS } from './weapons.rules';

/// The crates there are: one per weapon, for the weapon itself ("gun") and for its magazines ("ammo").
export interface Crate {
  name: string;
  model: number;
  capacity: number;
  kind: string; // the weapon it is for, as in WEAPONS
  holds: 'gun' | 'ammo';
}

const GUN_MODEL = 1271;
const AMMO_MODEL = 2358;

const gun = (kind: string, name: string, capacity: number): Crate => ({ kind, name, capacity, model: GUN_MODEL, holds: 'gun' });
const ammo = (kind: string, name: string, capacity: number): Crate => ({ kind, name, capacity, model: AMMO_MODEL, holds: 'ammo' });

export const CRATES: Record<string, Crate> = {
  'crate:gun:pistol': gun('pistol', 'Caja de pistolas', 20),
  'crate:gun:deagle': gun('deagle', 'Caja de Desert Eagle', 15),
  'crate:gun:shotgun': gun('shotgun', 'Caja de escopetas', 10),
  'crate:gun:mp5': gun('mp5', 'Caja de MP5', 12),
  'crate:gun:ak47': gun('ak47', 'Caja de AK-47', 10),
  'crate:gun:m4': gun('m4', 'Caja de M4', 10),
  'crate:ammo:pistol': ammo('pistol', 'Munición de 9 mm', 60),
  'crate:ammo:deagle': ammo('deagle', 'Munición D. Eagle', 50),
  'crate:ammo:shotgun': ammo('shotgun', 'Munición de escopeta', 40),
  'crate:ammo:mp5': ammo('mp5', 'Munición de MP5', 50),
  'crate:ammo:ak47': ammo('ak47', 'Munición de AK-47', 40),
  'crate:ammo:m4': ammo('m4', 'Munición de M4', 40),
};

const KEY = /^(crate:(?:gun|ammo):[a-z0-9]+):CJ-\d{6,}$/;

export const crateKey = (type: string, serial: number) => `${type}:CJ-${String(serial).padStart(6, '0')}`;

/// The crate behind an item key, if it is one.
export function crateOf(key: string): Crate | undefined {
  const type = KEY.exec(key)?.[1];
  return type && Object.hasOwn(CRATES, type) ? CRATES[type] : undefined;
}

/// What goes in it: how it is called and how it looks.
export const contentOf = (crate: Crate) =>
  crate.holds === 'gun' ? WEAPONS[crate.kind] : MAGAZINES[WEAPONS[crate.kind].magazine];

/// How long a crate lies on the ground, in minutes, since it was last touched.
export const crateMinutes = (count: number) => (count > 0 ? 24 * 60 : 60);

/// What the staff asks for: a crate type and whether it comes full.
const ORDER = /^(crate:(?:gun|ammo):[a-z0-9]+):(full|empty)$/;
export function crateOrder(key: string): { type: string; full: boolean } | undefined {
  const match = ORDER.exec(key);
  return match && Object.hasOwn(CRATES, match[1]) ? { type: match[1], full: match[2] === 'full' } : undefined;
}
