/// What the depot offers and how a parcel is paid, with no database or game.
import { createHash } from 'crypto';
import { DEPOT, DESTINATIONS, Point, deliveryPay, distance } from './job.rules';

export type ParcelKind = 'normal' | 'urgent' | 'fragile' | 'route';

/// Player level (experience) that opens each kind.
export const KIND_LEVEL: Record<ParcelKind, number> = { normal: 1, urgent: 2, fragile: 3, route: 4 };

export const KIND_NAME: Record<ParcelKind, string> = {
  normal: 'Normal',
  urgent: 'Urgente',
  fragile: 'Frágil',
  route: 'Ruta de tres paradas',
};

export const OFFER_SLOT_SECONDS = 300;
export const OFFER_COUNT = 3;

export interface Stop extends Point {
  name: string;
}

export interface Offer {
  kind: ParcelKind;
  stops: Stop[];
  /// Along the whole way, from the depot, in metres.
  metres: number;
  /// What the parcel pays on its own, without rush or tip.
  pay: number;
}

export const slotOf = (now: Date = new Date()) => Math.floor(now.getTime() / 1000 / OFFER_SLOT_SECONDS);
export const secondsLeftInSlot = (now: Date = new Date()) =>
  OFFER_SLOT_SECONDS - (Math.floor(now.getTime() / 1000) % OFFER_SLOT_SECONDS);
/// An offer stays valid until the end of the next slot, so that choosing at the turn of the clock works.
export const slotIsValid = (slot: number, now: Date = new Date()) => slot === slotOf(now) || slot === slotOf(now) - 1;

export const kindsAt = (level: number): ParcelKind[] =>
  (Object.keys(KIND_LEVEL) as ParcelKind[]).filter((k) => KIND_LEVEL[k] <= level);

/// Fragile parcels are driven carefully and route ones add a stop's worth of effort.
export const KIND_PAY: Record<ParcelKind, number> = { normal: 1, urgent: 1, fragile: 1.15, route: 1.1 };

export function pathMetres(stops: Point[]): number {
  let at: Point = DEPOT;
  let total = 0;
  for (const stop of stops) {
    total += distance(at, stop);
    at = stop;
  }
  return total;
}

export function payFor(kind: ParcelKind, stops: Point[], jobLevel: number): number {
  let at: Point = DEPOT;
  let base = 0;
  for (const stop of stops) {
    base += deliveryPay(distance(at, stop), jobLevel);
    at = stop;
  }
  return Math.round(base * KIND_PAY[kind]);
}

const bytes = (characterId: string, slot: number) => createHash('sha256').update(`offers:${characterId}:${slot}`).digest();

/// Three offers for a person in a slot of five minutes: the same ones however many times
/// they ask. One is always a normal parcel; the others come from what their level opens.
export function offersFor(characterId: string, slot: number, level: number, jobLevel: number): Offer[] {
  const seed = bytes(characterId, slot);
  const kinds = kindsAt(level);
  const picked: ParcelKind[] = ['normal'];
  for (let i = 1; i < OFFER_COUNT; i++) {
    // Prefer something not offered yet, so that the choice is a choice.
    const fresh = kinds.filter((k) => !picked.includes(k));
    const pool = fresh.length ? fresh : kinds;
    picked.push(pool[seed[i] % pool.length]);
  }
  const used = new Set<string>();
  const chooseDestination = (n: number, avoid: Set<string>) => {
    const free = DESTINATIONS.filter((d) => !avoid.has(d.name));
    return free[seed[8 + n] % free.length];
  };
  return picked.map((kind, i) => {
    const count = kind === 'route' ? 3 : 1;
    const avoid = new Set(used);
    const stops: Stop[] = [];
    for (let leg = 0; leg < count; leg++) {
      const d = chooseDestination(i * 4 + leg, avoid);
      avoid.add(d.name);
      stops.push({ name: d.name, x: d.x, y: d.y, z: d.z });
    }
    used.add(stops[0].name);
    return { kind, stops, metres: pathMetres(stops), pay: payFor(kind, stops, jobLevel) };
  });
}

// --- Rush, condition and tip ---

/// Extra for an urgent parcel: up to this share of the pay, falling to nothing at the deadline.
export const RUSH_SHARE = 0.1;
/// How long an urgent parcel has: the way at a fair speed, plus a minute.
export const rushSeconds = (metres: number) => Math.round(metres / 12 + 60);

export function rushNow(basePay: number, secondsLeft: number, totalSeconds: number): number {
  if (totalSeconds <= 0 || secondsLeft <= 0) return 0;
  return Math.round(basePay * RUSH_SHARE * Math.min(1, secondsLeft / totalSeconds));
}

/// What the game reports can only make the parcel worse than it was: improving it
/// between stops is not believed. Always 0 to 100.
export const conditionAfter = (stored: number, reported: number): number =>
  Math.max(0, Math.min(100, Math.floor(stored), Number.isFinite(reported) ? Math.floor(reported) : 0));

/// A parcel that arrives in bad shape pays less.
export const conditionFactor = (condition: number) => (condition >= 40 ? 1 : 0.7);

export const TIP_CAP = 0.4; // of the pay, whatever the sum says
export const SPEED_TIP = 0.07;
export const CONDITION_TIP = 0.06;
export const WEATHER_TIP = 0.02;

export interface TipInput {
  pay: number;
  /// Seconds from taking the parcel to handing it over.
  seconds: number;
  /// Metres of the whole way.
  metres: number;
  condition: number;
  weather: 'clear' | 'cloudy' | 'rain' | 'fog';
}

/// A tip for speed, a parcel in good shape and delivering in bad weather. Never more
/// than 40 % of the pay (the parts add up to 15 %, so the cap is a guard, not a target).
export function tipFor({ pay, seconds, metres, condition, weather }: TipInput): number {
  const fair = metres / 20 + 30;
  const quick = Math.max(0, Math.min(1, (2 * fair - seconds) / fair));
  const care = Math.max(0, Math.min(1, (condition - 50) / 50));
  const share = SPEED_TIP * quick + CONDITION_TIP * care + (weather === 'rain' || weather === 'fog' ? WEATHER_TIP : 0);
  return Math.round(pay * Math.min(TIP_CAP, share));
}

// --- What the person at the door says ---

export type Feel = 'good' | 'ok' | 'bad';
export const feelOf = (condition: number): Feel => (condition >= 80 ? 'good' : condition >= 50 ? 'ok' : 'bad');

const BY_CONDITION: Record<Feel, string[]> = {
  good: [
    'Perfecto, ni un rasguño. Gracias.',
    'Llegó como salió de la tienda. Qué gusto.',
    'Se nota el cuidado con que lo trajo.',
    'Justo lo que esperaba, y en perfecto estado.',
    'Ni una abolladura. Ojalá todos fueran así.',
  ],
  ok: [
    'Un par de golpes, pero sirve. Gracias.',
    'Llegó con algún golpecito. Bueno, es lo que hay.',
    'Podría venir mejor, pero está completo.',
    'Se le notó el camino a la caja. Gracias de todos modos.',
    'Con un poco de cinta queda bien. Gracias.',
  ],
  bad: [
    'Huy, esto viene muy golpeado...',
    'La caja está hecha un desastre. Gracias, supongo.',
    'Por poco no llega entero. La próxima, con más calma.',
    'Se oye algo suelto adentro. Mejor no lo abro aquí.',
    'Lo recibo, pero esto no es como debía venir.',
  ],
};

const BY_SPEED: Record<'fast' | 'slow', string[]> = {
  fast: [
    '¡Qué rápido! Apenas lo pedí.',
    'Ni tuve tiempo de sentarme. Gracias.',
    'Llegó antes de lo que dijo la aplicación.',
    'Con esa velocidad, ya tiene cliente fijo.',
    'Casi lo veo llegar por la ventana.',
  ],
  slow: [
    'Ya empezaba a preocuparme, pero llegó.',
    'Se tomó su tiempo, ¿eh? Mejor tarde que nunca.',
    'Llevaba un rato esperando, pero gracias.',
    'Ya pensaba que se había perdido.',
    'Con calma se llega lejos... y a veces tarde.',
  ],
};

const BY_WEATHER: Record<'rain' | 'fog', string[]> = {
  rain: [
    'Con esta lluvia, qué esfuerzo. Pase, se está empapando.',
    'Mojado y todo, y aun así llegó. Gracias.',
    'Con este aguacero nadie quiere salir. Se agradece.',
    'Que no se le moje la caja, y a usted tampoco. Gracias.',
    'Qué cielo. Gracias por salir con esta lluvia.',
  ],
  fog: [
    'Con esta niebla, ¿cómo encontró la puerta?',
    'No se ve ni la esquina y aun así llegó.',
    'Qué valor, con tan poca visibilidad.',
    'Con la niebla, cualquiera se pierde. Gracias.',
    'Entre esta niebla apareció como un fantasma amable.',
  ],
};

export const PHRASES = { BY_CONDITION, BY_SPEED, BY_WEATHER };

export interface PhraseInput {
  condition: number;
  seconds: number;
  metres: number;
  weather: 'clear' | 'cloudy' | 'rain' | 'fog';
  /// Picks among the variants: the same delivery gets the same words.
  seed: string;
}

const pick = <T>(list: T[], seed: string, salt: string) =>
  list[createHash('sha256').update(`${seed}:${salt}`).digest().readUInt32BE(0) % list.length];

/// What the person at the door says: how the parcel looks and, if it fits, how quick
/// the trip was or the weather it came through.
export function phraseFor({ condition, seconds, metres, weather, seed }: PhraseInput): string {
  const lines = [pick(BY_CONDITION[feelOf(condition)], seed, 'condition')];
  const fair = metres / 20 + 30;
  if (weather === 'rain' || weather === 'fog') lines.push(pick(BY_WEATHER[weather], seed, 'weather'));
  else if (seconds <= fair) lines.push(pick(BY_SPEED.fast, seed, 'speed'));
  else if (seconds > fair * 2) lines.push(pick(BY_SPEED.slow, seed, 'speed'));
  return lines.join(' ');
}
