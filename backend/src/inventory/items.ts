import { itemTypes } from '../jobs/species.rules';

/// The catalogue: what exists, how much fits in a pocket and what it does.
export interface ItemType {
  name: string;
  max: number;
  model: number; // how it looks lying on the ground
  heal?: number;
  armor?: number;
}

const fishItems = itemTypes();

export const ITEMS: Record<string, ItemType> = {
  sandwich: { name: 'Bocadillo', max: 10, model: 2663, heal: 25 },
  soda: { name: 'Refresco', max: 10, model: 1546, heal: 10 },
  pizza: { name: 'Pizza', max: 5, model: 1582, heal: 50 },
  medkit: { name: 'Botiquín', max: 3, model: 1240, heal: 100 },
  vest: { name: 'Chaleco', max: 1, model: 1242, armor: 100 },
  rod: { name: 'Caña de pescar', max: 1, model: 18632 },
  fish: { name: 'Pescado', max: 20, model: 19630 },
  big_fish: { name: 'Pez grande', max: 10, model: 1604 },
  // One item per species and size (see jobs/species.rules.ts): they stack by what they are worth.
  ...fishItems.items,
};

export const itemType = (key: string): ItemType | undefined =>
  Object.hasOwn(ITEMS, key) ? ITEMS[key] : undefined;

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

/// How long a dropped item stays in the world.
export const GROUND_TTL_MINUTES = 60;
