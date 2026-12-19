/// What deserves waking someone up. No clock, network or database here.

export const GAME_SILENT_SECONDS = 90;
export const SLOW_TICK_MS = 200;
export const ERROR_RATIO = 0.05;
export const MIN_CALLS = 20;
export const BACKUP_MAX_HOURS = 26;

export interface Health {
  databaseUp: boolean;
  /// Seconds since the game server last reported; null when it never has.
  gameSilence: number | null;
  tickMaxMs: number;
  calls: number;
  errors: number;
  /// Age of the newest backup: null when there is none, undefined when not watched.
  backupHours?: number | null;
}

export function problems(h: Health): Record<string, string> {
  const found: Record<string, string> = {};
  if (!h.databaseUp) found.database = 'La base de datos no responde';
  if (h.gameSilence !== null && h.gameSilence > GAME_SILENT_SECONDS) {
    found.game = `El servidor de juego no da señales desde hace ${Math.round(h.gameSilence)} s`;
  }
  if (h.tickMaxMs > SLOW_TICK_MS) found.tick = `El juego se trabó: un ciclo tardó ${Math.round(h.tickMaxMs)} ms`;
  if (h.calls >= MIN_CALLS && h.errors / h.calls > ERROR_RATIO) {
    found.errors = `Fallan ${h.errors} de ${h.calls} peticiones al backend`;
  }
  if (h.backupHours === null) found.backup = 'No hay ninguna copia de seguridad';
  else if (h.backupHours !== undefined && h.backupHours > BACKUP_MAX_HOURS) {
    found.backup = `La última copia de seguridad tiene ${Math.round(h.backupHours)} h`;
  }
  return found;
}

/// What to announce: problems that just appeared and ones that went away.
export function changes(before: Record<string, string>, now: Record<string, string>): string[] {
  return [
    ...Object.keys(now).filter((k) => !(k in before)).map((k) => `🔴 ${now[k]}`),
    ...Object.keys(before).filter((k) => !(k in now)).map((k) => `🟢 Resuelto: ${before[k]}`),
  ];
}
