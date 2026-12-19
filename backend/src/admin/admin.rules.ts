export enum Action {
  KICK = 1,
  BAN = 2,
  GOTO = 3,
  BRING = 4,
  SUICIDE = 5,
  TELEPORT = 6,
  SPECTATE = 7,
}

export const MIN_LEVEL: Record<Action, number> = {
  [Action.KICK]: 1,
  [Action.BAN]: 2,
  [Action.GOTO]: 1,
  [Action.BRING]: 1,
  [Action.SUICIDE]: 1,
  [Action.TELEPORT]: 1,
  [Action.SPECTATE]: 1,
};

export const MAX_BAN_HOURS = 24 * 365;

interface Request {
  action: Action;
  actorLevel: number;
  targetLevel: number;
  self: boolean;
  reason: string;
  banHours: number;
}

/// Why a staff action is not allowed, or null when it is.
export function denialReason(r: Request): string | null {
  const needed = MIN_LEVEL[r.action];
  if (needed === undefined || r.actorLevel < needed) return 'No tienes permiso';
  if (r.action === Action.SUICIDE || r.action === Action.TELEPORT) return r.self ? null : 'Solo puedes usarlo contigo';
  if (r.self) return 'No puedes hacerlo contigo';
  // Going to someone does nothing to them, so rank does not matter there.
  if (r.action !== Action.GOTO && r.action !== Action.SPECTATE && r.actorLevel <= r.targetLevel) {
    return 'Esa persona tiene tu rango o uno mayor';
  }
  if ((r.action === Action.KICK || r.action === Action.BAN) && !r.reason.trim()) {
    return 'Indica el motivo';
  }
  if (r.action === Action.BAN && (r.banHours < 1 || r.banHours > MAX_BAN_HOURS)) {
    return `Las horas deben estar entre 1 y ${MAX_BAN_HOURS}`;
  }
  return null;
}
