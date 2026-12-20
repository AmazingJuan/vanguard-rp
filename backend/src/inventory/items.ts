import { isSpeciesItem, itemTypes } from '../jobs/species.rules';
import { Crate, crateOf } from './crates.rules';
import { MAGAZINES, Weapon, weaponOf } from './weapons.rules';

/// The catalogue: what exists, how much fits in a pocket and what it does.
export interface ItemType {
  name: string;
  max: number;
  model: number; // how it looks lying on the ground
  heal?: number;
  armor?: number;
  size?: number; // 1 when not said; above POCKET_SIZE it is only carried in the hands
  weapon?: Weapon; // one of a kind, with its serial number in the key
  crate?: Crate; // one of a kind too, with things inside
  spared?: boolean; // not spent on someone who would get nothing from it
}

/// How many different things fit in the bag. Equal ones pile up in one slot.
export const BAG_SLOTS = 10;
export const POCKET_SIZE = 2;

export const fitsPocket = (type: ItemType) => (type.size ?? 1) <= POCKET_SIZE;

export const isFish = (key: string) => key === 'fish' || key === 'big_fish' || isSpeciesItem(key);

/// Slots taken by these things. All the fish goes in one bucket: there are thirty kinds of it.
/// What is carried in the arms takes none.
export const slotsUsed = (keys: string[]) =>
  new Set(keys.filter((key) => itemType(key) && fitsPocket(itemType(key)!)).map((key) => (isFish(key) ? 'fish' : key))).size;

const fishItems = itemTypes();

/// What counts as having something to eat. For now the shops never run out of it.
export const FOOD = ['sandwich', 'soda', 'pizza'];

export const ITEMS: Record<string, ItemType> = {
  sandwich: { name: 'Bocadillo', max: 10, model: 2663, heal: 25 },
  soda: { name: 'Refresco', max: 10, model: 1546, heal: 10 },
  pizza: { name: 'Pizza', max: 5, model: 1582, heal: 50 },
  medkit: { name: 'Botiquín', max: 3, model: 1240, heal: 100, spared: true },
  vest: { name: 'Chaleco', max: 1, model: 1242, armor: 100, size: 2, spared: true },
  rod: { name: 'Caña de pescar', max: 1, model: 18632, size: 2 },
  fish: { name: 'Pescado', max: 20, model: 19630 },
  big_fish: { name: 'Pez grande', max: 10, model: 1604 },
  // One item per species and size (see jobs/species.rules.ts): they stack by what they are worth.
  ...fishItems.items,
  ...Object.fromEntries(Object.entries(MAGAZINES).map(([key, { name, model }]) => [key, { name, model, max: 5 }])),
};

export const isMagazine = (key: string) => Object.hasOwn(MAGAZINES, key);

export function itemType(key: string): ItemType | undefined {
  if (Object.hasOwn(ITEMS, key)) return ITEMS[key];
  const crate = crateOf(key);
  if (crate) return { name: crate.name, model: crate.model, max: 1, size: POCKET_SIZE + 1, crate };
  const weapon = weaponOf(key);
  return weapon && { name: weapon.name, model: weapon.model, max: 1, size: 2, weapon };
}

interface Shop {
  sells: Record<string, number>; // item -> price
  buys: Record<string, number>; // item -> what it pays
}

/// By the interior a door leads to: staff open a shop by creating its door.
export const SHOPS: Record<string, Shop> = {
  'Tienda 24/7': {
    sells: { sandwich: 8, soda: 4, medkit: 60, rod: 120 },
    // The old ones keep their value; the species are paid by size.
    buys: { fish: 8, big_fish: 35, ...fishItems.buys },
  },
  'Pizzería': { sells: { pizza: 18, soda: 4 }, buys: {} },
  Hamburguesería: { sells: { sandwich: 8, soda: 4 }, buys: {} },
  Bar: { sells: { soda: 4, sandwich: 10 }, buys: {} },
  'Tienda de armas': { sells: { vest: 250 }, buys: {} },
  'Tienda de ropa': { sells: {}, buys: {} }, // outfits: see clothes.ts
};

export const shopOf = (interior: string): Shop | undefined =>
  Object.hasOwn(SHOPS, interior) ? SHOPS[interior] : undefined;

/// How long a dropped thing stays in the world, in minutes. Each one is a marker every client is
/// told about, and there is room for about a thousand: nothing may lie there for ever.
/// For a crate see crateMinutes.
export const groundMinutes = (key: string) => (itemType(key)?.weapon || isMagazine(key) ? 24 * 60 : 60);
