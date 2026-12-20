/// Jobs along a route: what they are, where they go and what they pay. No database or game.
import { createHash } from 'crypto';
import { placed } from '../common/test-airport';
import { DEPOT, Point } from '../jobs/job.rules';

export type WorkKind = 'garbage' | 'bus' | 'truck';

export interface Stop extends Point {
  name: string;
  /// The end of every route: the vehicle is handed back where it was lent.
  home?: boolean;
}

export interface Job {
  name: string;
  /// The unit of the route, for "10 contenedores".
  unit: [one: string, many: string];
  stops: number; // without the way back
  /// Getting off and doing it on foot, or standing still with the vehicle.
  onFoot: boolean;
  /// How long doing it takes.
  holdMs: number;
  /// Seconds a stop takes altogether (parking, getting off, getting back), for the pay.
  stopSeconds: number;
  vehicle: number; // the game's model
}

/// Another job like these is one more entry here (and its name in FactKind).
export const JOBS: Record<WorkKind, Job> = {
  garbage: { name: 'Basurero', unit: ['contenedor', 'contenedores'], stops: 10, onFoot: true, holdMs: 3000, stopSeconds: 25, vehicle: 408 },
  bus: { name: 'Autobús', unit: ['parada', 'paradas'], stops: 8, onFoot: false, holdMs: 5000, stopSeconds: 25, vehicle: 431 },
  truck: { name: 'Camionero', unit: ['viaje', 'viajes'], stops: 1, onFoot: false, holdMs: 8000, stopSeconds: 40, vehicle: 455 },
};
export const KINDS = Object.keys(JOBS) as WorkKind[];
export const jobOf = (kind: string): Job | undefined => (Object.hasOwn(JOBS, kind) ? JOBS[kind as WorkKind] : undefined);

const CITY_STOPS: Stop[] = [
  { name: 'Hospital', x: 1172.0, y: -1323.3, z: 15.4 },
  { name: 'Ayuntamiento', x: 1481.0, y: -1749.0, z: 13.5 },
  { name: 'Comisaría', x: 1553.0, y: -1675.0, z: 16.2 },
  { name: 'Pizzería de Idlewood', x: 2105.0, y: -1806.0, z: 13.5 },
  { name: 'Gimnasio de Ganton', x: 2229.0, y: -1721.0, z: 13.5 },
  { name: 'Grove Street', x: 2495.0, y: -1687.0, z: 13.5 },
  { name: 'Unity Station', x: 1754.0, y: -1900.0, z: 13.5 },
  { name: 'Motel de Jefferson', x: 2233.0, y: -1159.0, z: 25.9 },
  { name: 'Lavadero de Willowfield', x: 2397.0, y: -1899.0, z: 13.5 },
  { name: 'Súper de Idlewood', x: 1833.0, y: -1842.0, z: 13.5 },
  { name: 'Gasolinera de Idlewood', x: 1938.0, y: -1772.0, z: 13.4 },
  { name: 'Gasolinera de Temple', x: 1004.0, y: -939.0, z: 42.2 },
  { name: 'Taller de Idlewood', x: 2071.0, y: -1831.0, z: 13.5 },
];

/// Around the terminal: across the road and in its middle.
const AIRPORT_STOPS: Stop[] = [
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

/// Filling stations of the game's own map, out of town: there is room for a truck.
/// To check on a client. Distances ignore the height, so an approximate one is harmless.
const ROAD_STOPS: Stop[] = [
  { name: 'Gasolinera de Dillimore', x: 655.0, y: -565.0, z: 16.3 },
  { name: 'Gasolinera de Montgomery', x: 1381.5, y: 459.5, z: 20.3 },
  { name: 'Gasolinera de Flint', x: -90.7, y: -1169.5, z: 2.4 },
  { name: 'Gasolinera de Whetstone', x: -1606.0, y: -2713.5, z: 48.5 },
  { name: 'Gasolinera de Angel Pine', x: -2243.5, y: -2560.5, z: 31.9 },
];

export const STOPS = placed(CITY_STOPS, AIRPORT_STOPS);
export const FAR_STOPS = placed(ROAD_STOPS, AIRPORT_STOPS);
/// On the kerb in front of the centre, where the vehicles are lent (kParking in the game).
export const HOME: Stop = { name: 'Central de trabajo', x: 1622.0, y: -2313.0, z: 13.5, home: true };

/// The first route of someone's life is short: money comes within minutes.
export const STARTER_STOPS = 4;
/// Two stops in a row are at least this far apart when there is a choice.
export const STOP_GAP = 40;

export const REACH = 25; // how close to the stop counts, for a long vehicle
export const HOME_REACH = 12;
export const JOIN_REACH = 40; // of the centre
export const MAX_CREW = 3;
export const CREW_PERCENT = 25;
export const TOP_SPEED = 45; // metres per second in a straight line, generous
export const RUN_MINUTES = 15; // without finishing a stop, it is over (kIdle in the game)

/// What an hour of work is worth, and how fast a route is taken to go (in a straight line).
export const HOURLY_PAY = 600;
export const ROUTE_SPEED = 10;

/// On the ground: two points one above the other are the same stop.
export const flat = (a: Point, b: Point) => Math.hypot(a.x - b.x, a.y - b.y);

const hash = (text: string) => createHash('sha256').update(text).digest().readUInt32BE(0);

/// The stops of a route: the same for the same seed, so that what is shown is what one gets.
/// They are taken in a sensible order, the nearest first. Every route ends where it began.
export function routeFor(kind: WorkKind, seed: string, starter = false): Stop[] {
  const shuffled = (pool: Stop[]) =>
    pool.map((stop) => ({ stop, key: hash(`${seed}:${stop.name}`) })).sort((a, b) => a.key - b.key).map((s) => s.stop);
  if (kind === 'truck') {
    const near = FAR_STOPS.reduce((best, s) => (flat(DEPOT, s) < flat(DEPOT, best) ? s : best));
    return [starter ? near : shuffled(FAR_STOPS)[0], HOME];
  }
  const left = shuffled(STOPS).slice(0, starter ? STARTER_STOPS : JOBS[kind].stops);
  const route: Stop[] = [];
  let at: Point = DEPOT;
  while (left.length) {
    const sorted = [...left].sort((a, b) => flat(at, a) - flat(at, b));
    const next = sorted.find((s) => flat(at, s) >= STOP_GAP) ?? sorted[sorted.length - 1];
    left.splice(left.indexOf(next), 1);
    route.push(next);
    at = next;
  }
  return [...route, HOME];
}

export function metresOf(route: Point[]): number {
  let at: Point = DEPOT;
  let total = 0;
  for (const stop of route) {
    total += flat(at, stop);
    at = stop;
  }
  return total;
}

/// By the time it takes, so that every job is worth the same per hour wherever it goes.
export const secondsFor = (kind: WorkKind, route: Point[]) =>
  metresOf(route) / ROUTE_SPEED + route.length * JOBS[kind].stopSeconds;
export const payFor = (kind: WorkKind, route: Point[]) => Math.max(1, Math.round((secondsFor(kind, route) * HOURLY_PAY) / 3600));

/// Each one is paid for the stops they were at, and a quarter more for those done in company.
export const shareOf = (pay: number, stops: number, teamStops: number, total: number) =>
  Math.round((pay * (stops + (teamStops * CREW_PERCENT) / 100)) / total);

/// Enough of the route to say that they did it (for errands, goals and experience).
export const tookPart = (stops: number, total: number) => stops * 2 >= total;

/// The least a stop can take, coming from the one before.
export const leastSeconds = (kind: WorkKind, from: Point, to: Point) => flat(from, to) / TOP_SPEED + JOBS[kind].holdMs / 1000;

export function detailOf(kind: WorkKind, route: Stop[]): string {
  if (kind === 'truck') return `Ida y vuelta: ${route[0].name}`;
  const [one, many] = JOBS[kind].unit;
  const count = route.filter((s) => !s.home).length;
  return `${count} ${count === 1 ? one : many}`;
}
