/// Numbers and permissions of vehicles, with no database or game.
import { placed } from '../common/test-airport';

export interface Point {
  x: number;
  y: number;
  z: number;
}

export interface Model {
  name: string;
  model: number; // the game's id
  price: number;
  tank: number; // litres
  perKm: number; // litres
}

/// What the dealer sells.
export const MODELS: Record<string, Model> = {
  faggio: { name: 'Faggio', model: 462, price: 600, tank: 8, perKm: 1 },
  manana: { name: 'Manana', model: 410, price: 1800, tank: 40, perKm: 2.5 },
  premier: { name: 'Premier', model: 426, price: 4500, tank: 55, perKm: 3 },
  sanchez: { name: 'Sanchez', model: 468, price: 5000, tank: 14, perKm: 1.5 },
  bobcat: { name: 'Bobcat', model: 422, price: 6000, tank: 65, perKm: 4 },
  sultan: { name: 'Sultan', model: 560, price: 12000, tank: 55, perKm: 4 },
};

export const modelOf = (key: string): Model | undefined =>
  Object.hasOwn(MODELS, key) ? MODELS[key] : undefined;

export enum PlaceKind {
  DEALER = 1,
  DEPOT = 2,
  FUEL = 3,
  WORKSHOP = 4,
}

type VehiclePlace = { kind: PlaceKind; name: string; position: Point };

const CITY_PLACES: VehiclePlace[] = [
  { kind: PlaceKind.DEALER, name: 'Concesionario', position: { x: 2131.8, y: -1150.3, z: 24.1 } },
  { kind: PlaceKind.DEPOT, name: 'Depósito municipal', position: { x: 1778.0, y: -1930.0, z: 13.4 } },
  { kind: PlaceKind.FUEL, name: 'Gasolinera de Idlewood', position: { x: 1938.0, y: -1772.0, z: 13.4 } },
  { kind: PlaceKind.FUEL, name: 'Gasolinera de Temple', position: { x: 1004.0, y: -939.0, z: 42.2 } },
  { kind: PlaceKind.WORKSHOP, name: 'Taller de Idlewood', position: { x: 2071.0, y: -1831.0, z: 13.5 } },
];

/// Far enough apart that the rows of parked vehicles of the dealer and the depot do not meet.
const AIRPORT_PLACES: VehiclePlace[] = [
  { kind: PlaceKind.DEALER, name: 'Concesionario', position: { x: 1712.0, y: -2327.0, z: 13.54 } },
  { kind: PlaceKind.DEPOT, name: 'Depósito municipal', position: { x: 1750.0, y: -2327.0, z: 13.54 } },
  { kind: PlaceKind.FUEL, name: 'Gasolinera del Aeropuerto', position: { x: 1725.0, y: -2327.0, z: 13.54 } },
  { kind: PlaceKind.WORKSHOP, name: 'Taller del Aeropuerto', position: { x: 1737.0, y: -2327.0, z: 13.54 } },
];

export const PLACES = placed(CITY_PLACES, AIRPORT_PLACES);

export const PLACE_REACH = 15;
export const VEHICLE_REACH = 6;
export const MAX_VEHICLES_PER_CHARACTER = 2;
export const FUEL_PRICE = 3; // per litre
export const TOW_FEE = 150;
export const TRUNK_CAPACITY = 30; // objects
export const IDLE_LITRES_PER_SECOND = 1 / 180;
export const MIN_HEALTH = 300; // below 250 the game sets it on fire

export const distance = (a: Point, b: Point) => Math.hypot(a.x - b.x, a.y - b.y, a.z - b.z);

export const isAt = (kind: PlaceKind, point: Point | undefined) =>
  !!point && PLACES.some((p) => p.kind === kind && distance(p.position, point) <= PLACE_REACH);

/// Fuel left after driving. Junk reports (negative, absurd) burn nothing.
export function fuelAfter(fuel: number, model: Model, metres: number, engineSeconds: number): number {
  const sane = (n: number, max: number) => (n > 0 && n <= max ? n : 0);
  const used = (sane(metres, 10_000) / 1000) * model.perKm + sane(engineSeconds, 120) * IDLE_LITRES_PER_SECOND;
  return Math.max(0, fuel - used);
}

export interface Damage {
  health: number;
  panels: number;
  doors: number;
  lights: number;
  tyres: number;
}

/// 0 when there is nothing to fix.
export function repairCost(d: Damage): number {
  const body = Math.ceil(Math.max(0, 1000 - d.health) * 0.4);
  const parts = [d.panels, d.doors, d.lights, d.tyres].filter((p) => p !== 0).length * 40;
  return body + parts;
}

export const refundFor = (price: number) => Math.floor(price / 2);

export enum VehicleAction {
  LOCK = 1,
  UNLOCK = 2,
  TRUNK = 3,
  REFUEL = 4,
  REPAIR = 5,
  GIVE_KEY = 6,
  CHANGE_LOCKS = 7,
  SELL = 8,
  TOW = 9,
}

export interface Situation {
  owner: boolean;
  hasKey: boolean; // a copy
  locked: boolean;
  impounded: boolean;
  near: boolean; // the person is next to the vehicle
  place: (kind: PlaceKind) => { person: boolean; vehicle: boolean };
  missingFuel: number;
  damaged: boolean;
}

/// Why it cannot be done, or null when it can.
export function vehicleDenial(action: VehicleAction, s: Situation): string | null {
  if (action === VehicleAction.TOW) {
    if (!s.owner) return 'No es tuyo';
    return s.place(PlaceKind.DEPOT).person ? null : 'Ve al depósito municipal';
  }
  if (s.impounded) return 'Está en el depósito';
  if (!s.near) return 'Acércate al vehículo';
  switch (action) {
    case VehicleAction.LOCK:
    case VehicleAction.UNLOCK:
      if (!s.owner && !s.hasKey) return 'No tienes la llave';
      return (action === VehicleAction.LOCK) === s.locked ? 'Ya está así' : null;
    case VehicleAction.TRUNK:
      return s.locked ? 'Está cerrado con llave' : null;
    case VehicleAction.REFUEL:
      if (!s.place(PlaceKind.FUEL).vehicle) return 'Lleva el vehículo a una gasolinera';
      return s.missingFuel >= 1 ? null : 'El depósito está lleno';
    case VehicleAction.REPAIR:
      if (!s.place(PlaceKind.WORKSHOP).vehicle) return 'Lleva el vehículo al taller';
      return s.damaged ? null : 'No necesita reparación';
    case VehicleAction.GIVE_KEY:
    case VehicleAction.CHANGE_LOCKS:
      return s.owner ? null : 'No es tuyo';
    case VehicleAction.SELL:
      if (!s.owner) return 'No es tuyo';
      return s.place(PlaceKind.DEALER).vehicle ? null : 'Llévalo al concesionario';
    default:
      return 'No se puede';
  }
}

/// What to offer. Towing has its own menu, at the depot.
export function vehicleOptions(s: Situation): VehicleAction[] {
  return Object.values(VehicleAction)
    .filter((a): a is VehicleAction => typeof a === 'number' && a !== VehicleAction.TOW)
    .filter((a) => vehicleDenial(a, s) === null);
}

/// Every action a person could ask of a vehicle, each with the reason it cannot be done (null when it can).
/// Towing has its own menu, at the depot.
export function vehicleMenu(s: Situation): { action: VehicleAction; denied: string | null }[] {
  return Object.values(VehicleAction)
    .filter((a): a is VehicleAction => typeof a === 'number' && a !== VehicleAction.TOW)
    .map((action) => ({ action, denied: vehicleDenial(action, s) }));
}

/// How sound it is, from 0 to 100.
export const conditionOf = (health: number) =>
  Math.max(0, Math.min(100, Math.round(((health - MIN_HEALTH) / (1000 - MIN_HEALTH)) * 100)));
