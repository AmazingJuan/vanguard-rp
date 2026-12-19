/// Numbers of the jobs, with no database or game.
import { placed } from '../common/test-airport';

export interface Point {
  x: number;
  y: number;
  z: number;
}

/// Where parcels are collected, next to where new people arrive.
export const DEPOT: Point = { x: 1622.0, y: -2324.0, z: 13.5 };

const CITY_DESTINATIONS: ({ name: string } & Point)[] = [
  { name: 'Hospital', x: 1172.0, y: -1323.3, z: 15.4 },
  { name: 'Ayuntamiento', x: 1481.0, y: -1749.0, z: 13.5 },
  { name: 'Comisaría', x: 1553.0, y: -1675.0, z: 16.2 },
  { name: 'Pizzería de Idlewood', x: 2105.0, y: -1806.0, z: 13.5 },
  { name: 'Gimnasio de Ganton', x: 2229.0, y: -1721.0, z: 13.5 },
  { name: 'Casa en Grove Street', x: 2495.0, y: -1687.0, z: 13.5 },
  { name: 'Unity Station', x: 1754.0, y: -1900.0, z: 13.5 },
  { name: 'Motel de Jefferson', x: 2233.0, y: -1159.0, z: 25.9 },
  { name: 'Lavadero de Willowfield', x: 2397.0, y: -1899.0, z: 13.5 },
  { name: 'Súper de Idlewood', x: 1833.0, y: -1842.0, z: 13.5 },
];

/// Around the terminal: across the road and in its middle.
const AIRPORT_DESTINATIONS: ({ name: string } & Point)[] = [
  { name: 'Terminal norte, puerta 1', x: 1587.0, y: -2244.4, z: 13.55 },
  { name: 'Terminal norte, puerta 2', x: 1604.0, y: -2243.2, z: 13.54 },
  { name: 'Terminal norte, puerta 3', x: 1636.0, y: -2241.5, z: 13.63 },
  { name: 'Terminal norte, puerta 4', x: 1665.0, y: -2243.7, z: 13.54 },
  { name: 'Terminal norte, puerta 5', x: 1686.0, y: -2242.9, z: 13.55 },
  { name: 'Terminal norte, puerta 6', x: 1713.0, y: -2243.2, z: 13.54 },
  { name: 'Terminal norte, puerta 7', x: 1737.0, y: -2240.8, z: 13.54 },
  { name: 'Patio central, oeste', x: 1632.0, y: -2269.9, z: 13.5 },
  { name: 'Patio central, este', x: 1675.0, y: -2279.1, z: 13.54 },
  { name: 'Patio central, sur', x: 1702.0, y: -2311.4, z: 13.54 },
];

export const DESTINATIONS = placed(CITY_DESTINATIONS, AIRPORT_DESTINATIONS);

/// The pier of Santa Maria. At the airport there is no water: only a corner to cast from,
/// small so that it does not offer fishing next to everything else.
export const FISHING_SPOT: Point = placed({ x: 370.0, y: -2070.0, z: 7.8 }, { x: 1592.0, y: -2329.0, z: 13.55 });
export const FISHING_RADIUS = placed(60, 6);

export const REACH = 12; // how close counts as being there
export const TOP_SPEED = 45; // metres per second, generous for a moped
export const DELIVERY_MINUTES = 15;
export const FISH_COOLDOWN_SECONDS = 6;
export const MAX_LEVEL = 5;

export const distance = (a: Point, b: Point) => Math.hypot(a.x - b.x, a.y - b.y, a.z - b.z);

/// The first package goes around the corner, so money comes within minutes.
export const firstDestination = () =>
  DESTINATIONS.reduce((best, d) => (distance(DEPOT, d) < distance(DEPOT, best) ? d : best));

/// 5 jobs for level 1, 20 for 2, 45 for 3...
export const levelFor = (completed: number) => Math.min(MAX_LEVEL, Math.floor(Math.sqrt(completed / 5)));

/// A base fare, something per distance, and 10 % more per level.
export function deliveryPay(metres: number, level: number): number {
  return Math.round((20 + metres * 0.04) * (1 + level * 0.1));
}

export type Catch = 'fish' | 'big_fish' | null;

/// `roll` is uniform in [0, 1). Experience makes big ones likelier, and rain
/// makes fewer casts come back empty (one in ten instead of one in five).
export function catchFor(roll: number, level: number, raining = false): Catch {
  const big = 0.1 + level * 0.02;
  if (roll < big) return 'big_fish';
  return roll < (raining ? 0.9 : 0.8) ? 'fish' : null;
}
