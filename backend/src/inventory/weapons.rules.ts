/// The weapons there are. Each one made has its own serial number, at the end of its item key.
export interface Weapon {
  name: string;
  gameId: number; // the game's weapon number
  model: number;
  long: boolean; // one short and one long at most; the long one is seen on the back
  magazine: string; // the item that loads it
}

export interface Magazine {
  name: string;
  model: number;
  rounds: number;
}

export const MAGAZINES: Record<string, Magazine> = {
  mag_pistol: { name: 'Cargador de pistola', model: 19995, rounds: 17 },
  mag_deagle: { name: 'Cargador D. Eagle', model: 19995, rounds: 7 },
  mag_shotgun: { name: 'Cartuchos escopeta', model: 19832, rounds: 8 },
  mag_mp5: { name: 'Cargador de MP5', model: 19995, rounds: 30 },
  mag_ak47: { name: 'Cargador de AK-47', model: 19995, rounds: 30 },
  mag_m4: { name: 'Cargador de M4', model: 19995, rounds: 50 },
};

export const WEAPONS: Record<string, Weapon> = {
  pistol: { name: 'Pistola 9 mm', gameId: 22, model: 346, long: false, magazine: 'mag_pistol' },
  deagle: { name: 'Desert Eagle', gameId: 24, model: 348, long: false, magazine: 'mag_deagle' },
  shotgun: { name: 'Escopeta', gameId: 25, model: 349, long: true, magazine: 'mag_shotgun' },
  mp5: { name: 'MP5', gameId: 29, model: 353, long: true, magazine: 'mag_mp5' },
  ak47: { name: 'AK-47', gameId: 30, model: 355, long: true, magazine: 'mag_ak47' },
  m4: { name: 'M4', gameId: 31, model: 356, long: true, magazine: 'mag_m4' },
};

/// How many magazines' worth of bullets a weapon takes. Loading adds them: none is lost.
export const MAGAZINES_INSIDE = 3;

/// Staff level needed to make weapons and magazines out of nothing.
export const CREATE_LEVEL = 2;

const KEY = /^weapon:([a-z0-9]+):VG-\d{6,}$/;

export const weaponKey = (kind: string, serial: number) => `weapon:${kind}:VG-${String(serial).padStart(6, '0')}`;

/// The weapon behind an item key, if it is one.
export function weaponOf(key: string): Weapon | undefined {
  const kind = KEY.exec(key)?.[1];
  return kind && Object.hasOwn(WEAPONS, kind) ? WEAPONS[kind] : undefined;
}

export const capacityOf = (weapon: Weapon) => MAGAZINES[weapon.magazine].rounds * MAGAZINES_INSIDE;
