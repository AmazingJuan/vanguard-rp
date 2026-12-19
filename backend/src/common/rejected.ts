import { Status } from './status';

/// A request the rules refuse. The message is shown to the player as it is.
export class Rejected extends Error {
  constructor(
    readonly status: Status,
    message: string,
  ) {
    super(message);
  }
}

/// Turns a refusal into a normal answer; anything else is a real failure.
export function refusal(err: unknown) {
  if (!(err instanceof Rejected)) throw err;
  return { status: err.status, message: err.message };
}
