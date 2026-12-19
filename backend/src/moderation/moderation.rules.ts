export const MODERATOR = 1;
export const SANCTIONER = 2;
export const OWNER = 3;

export const MIN_REASON = 3;
export const MAX_REASON = 120;

/// Why this rank cannot sanction or change that one, or null when it can.
export function outranks(actorLevel: number, needed: number, targetLevel: number): string | null {
  if (actorLevel < needed) return 'No tienes permiso';
  if (actorLevel <= targetLevel) return 'Esa persona tiene tu rango o uno mayor';
  return null;
}

export function cleanReason(reason: string): string | null {
  const text = reason.trim().slice(0, MAX_REASON);
  return text.length >= MIN_REASON ? text : null;
}
