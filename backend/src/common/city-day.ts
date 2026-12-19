/// The calendar of the city: its days change at its own midnight.
export const CITY_TIMEZONE = process.env.CITY_TIMEZONE ?? 'America/Bogota';

/// The calendar day in the city, as YYYY-MM-DD.
export function cityDay(now: Date = new Date(), timeZone = CITY_TIMEZONE): string {
  return new Intl.DateTimeFormat('en-CA', { timeZone, year: 'numeric', month: '2-digit', day: '2-digit' }).format(now);
}
