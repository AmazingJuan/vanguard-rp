/// Mirror of rp.common.StatusCode; a test checks it against the .proto file.
export enum Status {
  OK = 1,
  INVALID_CREDENTIALS = 2,
  ALREADY_EXISTS = 3,
  ALREADY_ONLINE = 4,
  NOT_FOUND = 5,
  VALIDATION_ERROR = 6,
  INTERNAL_ERROR = 7,
  SESSION_INVALID = 8,
  CHARACTER_LIMIT = 9,
  TOO_MANY_ATTEMPTS = 10,
  FORBIDDEN = 11,
  BANNED = 12,
  INSUFFICIENT_FUNDS = 13,
}
