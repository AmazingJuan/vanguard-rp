/// Numbers of the food chain, with no database or game.
import { Point } from '../jobs/job.rules';

/// Where crates are packed and trucks are loaded.
export const WAREHOUSE: Point = { x: 2786.0, y: -2417.5, z: 13.6 };

/// What a shop runs out of. Medicine and tools never do.
export const FOOD = ['sandwich', 'soda', 'pizza'];

export const SHOP_CAPACITY = 30;
export const SHOP_OPENING_STOCK = 20;
/// With few people around, a shop refills itself this far, slowly.
export const SHOP_FLOOR = 5;
export const REFILL_SECONDS = 120;

export const WAREHOUSE_CAPACITY = 60; // bounds how much can be packed ahead of demand
export const HARVEST_PAY = 8;
export const HARVEST_COOLDOWN_SECONDS = 8;

export const TRUCK_LOAD = 10;
export const MIN_LOAD = 3; // a fuller shop is not worth the trip
export const FREIGHT_REACH = 15; // a truck cannot stop right at the door
export const TRUCK_SPEED = 45; // metres per second, generous
export const FREIGHT_MINUTES = 20;

export interface Stock {
  units: number;
  /// Seconds since the last recorded change.
  elapsed: number;
}

/// The city's own customers buy one unit every this many seconds, down to SHOP_SETTLES:
/// a shop nobody supplies never stays full, so there is always room for a truck.
export const CUSTOMER_SECONDS = 180;
export const SHOP_SETTLES = 12;

/// What is on the shelves now, and how much of the elapsed time that used up (the rest
/// stays on the clock). Below SHOP_FLOOR a shop refills; above SHOP_SETTLES it sells;
/// in between it stays as it is.
export function refilled({ units, elapsed }: Stock): { units: number; used: number } {
  if (units < SHOP_FLOOR) {
    const gained = Math.min(SHOP_FLOOR - units, Math.floor(elapsed / REFILL_SECONDS));
    const now = units + gained;
    return { units: now, used: now >= SHOP_FLOOR ? elapsed : gained * REFILL_SECONDS };
  }
  if (units > SHOP_SETTLES) {
    const sold = Math.min(units - SHOP_SETTLES, Math.floor(elapsed / CUSTOMER_SECONDS));
    const now = units - sold;
    return { units: now, used: now <= SHOP_SETTLES ? elapsed : sold * CUSTOMER_SECONDS };
  }
  return { units, used: elapsed };
}

export const loadFor = (stock: number) => Math.min(TRUCK_LOAD, SHOP_CAPACITY - stock);

/// Crates packed by people pay more than what the importer brings.
export const freightPay = (metres: number, packed: number, units: number) =>
  Math.round(30 + metres * 0.04 + packed * 3 + (units - packed));
