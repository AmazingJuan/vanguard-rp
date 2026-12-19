/// Development only (AIRPORT_TEST=true): every place of the city stands in front of the
/// airport, to try it all without crossing the map. The game server reads the same variable
/// (game-server/src/domain/places.hpp). Heights and obstacles come from the game's own
/// object list and from positions other servers recorded there, not from a client.
export const AIRPORT_TEST = process.env.AIRPORT_TEST === 'true' && process.env.RP_ENV !== 'production';

/// `airport` while testing, `city` otherwise.
export const placed = <T>(city: T, airport: T): T => (AIRPORT_TEST ? airport : city);
