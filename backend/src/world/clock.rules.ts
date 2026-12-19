/// The hour and weather of the city, worked out from the real clock: the same
/// for everyone and after a restart. The game server has the same function in
/// C++ to paint them (domain/world_clock.hpp); both tests check the same vectors.
/// 64-bit arithmetic: unix seconds and slots are BigInt.
export const GAME_DAY_SECONDS = 2n * 60n * 60n; // a game day lasts two real hours
export const SECONDS_PER_GAME_MINUTE = GAME_DAY_SECONDS / (24n * 60n);
export const WEATHER_SECONDS = 30n * 60n;

export type Weather = 'clear' | 'cloudy' | 'rain' | 'fog';

export interface GameTime {
  hour: number;
  minute: number;
}

export function gameTime(unixSeconds: bigint): GameTime {
  const minuteOfDay = Number((unixSeconds % GAME_DAY_SECONDS) / SECONDS_PER_GAME_MINUTE);
  return { hour: Math.floor(minuteOfDay / 60), minute: minuteOfDay % 60 };
}

/// Night is from eight in the evening to six in the morning.
export const isNight = ({ hour }: GameTime) => hour < 6 || hour >= 20;

const mask = (n: bigint) => BigInt.asUintN(64, n);

/// Clear most of the time; rain and fog are rare. Never a sandstorm.
export function weatherOfSlot(slot: bigint): Weather {
  let z = mask(slot + 0x9e3779b97f4a7c15n); // splitmix64
  z = mask((z ^ (z >> 30n)) * 0xbf58476d1ce4e5b9n);
  z = mask((z ^ (z >> 27n)) * 0x94d049bb133111ebn);
  z ^= z >> 31n;
  const roll = Number(z % 100n);
  if (roll < 62) return 'clear';
  if (roll < 82) return 'cloudy';
  if (roll < 93) return 'rain';
  return 'fog';
}

export const weatherAt = (unixSeconds: bigint) => weatherOfSlot(unixSeconds / WEATHER_SECONDS);

/// Seconds left of the current weather.
export const untilWeatherChange = (unixSeconds: bigint) => Number(WEATHER_SECONDS - (unixSeconds % WEATHER_SECONDS));

export interface Sky {
  time: GameTime;
  night: boolean;
  weather: Weather;
  /// What comes at the next change.
  next: Weather;
  secondsToChange: number;
}

export function skyAt(at: Date = new Date()): Sky {
  const unix = BigInt(Math.floor(at.getTime() / 1000));
  const time = gameTime(unix);
  return {
    time,
    night: isNight(time),
    weather: weatherAt(unix),
    next: weatherOfSlot(unix / WEATHER_SECONDS + 1n),
    secondsToChange: untilWeatherChange(unix),
  };
}

export const clockText = ({ hour, minute }: GameTime) => `${String(hour).padStart(2, '0')}:${String(minute).padStart(2, '0')}`;

/// When the next usable rain starts, in seconds from `now` (0 if it is raining): the
/// rain must start within `horizon` seconds and before `end`, and leave at least
/// `minUsable` seconds of it before `end`. Null when there is none. Weather is the same
/// for everyone and never random at the moment, so this can be promised.
export function rainWindow(now: Date, end: Date, horizon: number, minUsable: number): number | null {
  const from = Math.floor(now.getTime() / 1000);
  const until = Math.floor(end.getTime() / 1000);
  const slot = Number(WEATHER_SECONDS);
  let start = Math.floor(from / slot) * slot;
  while (start < until && start - from <= horizon) {
    if (weatherOfSlot(BigInt(start / slot)) === 'rain') {
      let stop = start + slot;
      while (stop < until && weatherOfSlot(BigInt(stop / slot)) === 'rain') stop += slot;
      stop = Math.min(stop, until);
      const begins = Math.max(start, from);
      if (begins - from <= horizon && stop - begins >= minUsable) return begins - from;
      start = stop;
    } else {
      start += slot;
    }
  }
  return null;
}

export const RAIN_HORIZON_SECONDS = 3 * 3600;
export const RAIN_MIN_SECONDS = 20 * 60;
