/// The calendar of the city: its days change at its own midnight.
export const CITY_TIMEZONE = process.env.CITY_TIMEZONE ?? 'America/Bogota';

/// The calendar day in the city, as YYYY-MM-DD.
export function cityDay(now: Date = new Date(), timeZone = CITY_TIMEZONE): string {
  return new Intl.DateTimeFormat('en-CA', { timeZone, year: 'numeric', month: '2-digit', day: '2-digit' }).format(now);
}

/// The first instant of the next calendar day in the city.
export function cityDayEnd(now: Date = new Date(), timeZone = CITY_TIMEZONE): Date {
  const today = cityDay(now, timeZone);
  let low = now.getTime();
  let high = low + 25 * 3600 * 1000;
  while (high - low > 1) {
    const mid = Math.floor((low + high) / 2);
    if (cityDay(new Date(mid), timeZone) === today) low = mid;
    else high = mid;
  }
  return new Date(high);
}
