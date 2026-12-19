/// Who may do what with a door. No database here.
export enum DoorAction {
  ENTER = 1,
  LOCK = 2,
  UNLOCK = 3,
  BUY = 4,
  SELL = 5,
  GIVE_KEY = 6,
  CHANGE_LOCKS = 7,
  SET_PRICE = 8,
  DELETE = 9,
}

export const DOOR_STAFF_LEVEL = 2;
export const MAX_DOOR_PRICE = 10_000_000;
export const MAX_DOORS_PER_CHARACTER = 3;
export const DOOR_WORLD_OFFSET = 1000;
export const DOOR_NAME = /^[\p{L}\p{N}][\p{L}\p{N} .'-]{1,30}[\p{L}\p{N}.]$/u;

export interface DoorState {
  price: number;
  ownerId: string | null;
  locked: boolean;
}

export interface Visitor {
  characterId: string;
  staffLevel: number;
  hasKey: boolean;
}

export const refundFor = (price: number) => Math.floor(price / 2);

/// The options to offer, in the order to show them.
export function doorOptions(door: DoorState, who: Visitor): DoorAction[] {
  const owner = door.ownerId === who.characterId;
  const staff = who.staffLevel >= DOOR_STAFF_LEVEL;
  const options: DoorAction[] = [];
  if (!door.locked || owner || who.hasKey) options.push(DoorAction.ENTER);
  if (owner || who.hasKey || staff) options.push(door.locked ? DoorAction.UNLOCK : DoorAction.LOCK);
  if (!door.ownerId && door.price > 0) options.push(DoorAction.BUY);
  if (owner) options.push(DoorAction.GIVE_KEY, DoorAction.CHANGE_LOCKS, DoorAction.SELL);
  if (staff) options.push(DoorAction.SET_PRICE, DoorAction.DELETE);
  return options;
}

/// Why the action is not allowed, or null when it is.
export function doorDenial(action: DoorAction, door: DoorState, who: Visitor): string | null {
  if (doorOptions(door, who).includes(action)) return null;
  if (action === DoorAction.ENTER) return 'La puerta está cerrada con llave';
  if (action === DoorAction.BUY) return 'No está en venta';
  return 'No puedes hacer eso con esta puerta';
}
