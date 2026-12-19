/// A line about the weather or the hour for a step that depends on it, with no database.
import { cityDayEnd } from '../common/city-day';
import { skyAt, rainWindow } from '../world/clock.rules';
import type { Advance, Errand } from './errands.rules';

export const minutesText = (seconds: number) => {
  const minutes = Math.max(1, Math.ceil(seconds / 60));
  return minutes < 60 ? `${minutes} min` : `${Math.floor(minutes / 60)} h ${String(minutes % 60).padStart(2, '0')} min`;
};

export function stepHint(errand: Errand, { step, done }: Advance, now: Date = new Date()): string {
  const wanted = errand.steps[step];
  if (done || !wanted?.when) return '';
  if (wanted.when === 'night') return skyAt(now).night ? 'Es de noche: ahora vale' : 'Solo vale de noche';
  const until = rainWindow(now, cityDayEnd(now), 24 * 3600, 1);
  if (until === null) return 'Hoy ya no llueve';
  return until === 0 ? 'Llueve ahora' : `Próxima lluvia: en ${minutesText(until)}`;
}
