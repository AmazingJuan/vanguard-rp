import { Injectable } from '@nestjs/common';
import * as argon2 from 'argon2';
import { randomUUID } from 'crypto';
import { DatabaseService } from '../infrastructure/database.service';
import { RedisService } from '../infrastructure/redis.service';

// Matches rp.common.StatusCode enum values in proto/common/types.proto
const STATUS_OK = 1;
const STATUS_INVALID_CREDENTIALS = 2;
const STATUS_ALREADY_EXISTS = 3;
const STATUS_ALREADY_ONLINE = 4;
const STATUS_VALIDATION_ERROR = 6;

// Characters SA-MP accepts in a nickname.
const USERNAME_REGEX = /^[A-Za-z0-9_\[\]().$@=]{3,24}$/;
const MIN_PASSWORD_LENGTH = 6;
const MAX_PASSWORD_LENGTH = 64;

export interface Credentials {
  username: string;
  password: string;
  ipAddress: string;
  serverId: string;
}

@Injectable()
export class AuthService {
  constructor(
    private readonly db: DatabaseService,
    private readonly redis: RedisService,
  ) {}

  async accountExists(username: string) {
    const res = await this.db.query(
      'SELECT 1 FROM accounts WHERE lower(username) = lower($1)',
      [username],
    );
    return { exists: res.rows.length > 0 };
  }

  async register({ username, password, ipAddress, serverId }: Credentials) {
    if (
      !USERNAME_REGEX.test(username) ||
      password.length < MIN_PASSWORD_LENGTH ||
      password.length > MAX_PASSWORD_LENGTH
    ) {
      return {
        status: STATUS_VALIDATION_ERROR,
        message: 'Invalid username or password length',
        accountId: '',
        sessionToken: '',
      };
    }

    if ((await this.accountExists(username)).exists) {
      return {
        status: STATUS_ALREADY_EXISTS,
        message: 'Username already taken',
        accountId: '',
        sessionToken: '',
      };
    }

    const passwordHash = await argon2.hash(password, { type: argon2.argon2id });
    const inserted = await this.db.query<{ id: string }>(
      `INSERT INTO accounts (username, password_hash, last_ip)
       VALUES ($1, $2, $3::inet)
       RETURNING id`,
      [username, passwordHash, ipAddress || null],
    );

    const accountId = inserted.rows[0].id;
    const sessionToken = randomUUID();
    if (!(await this.redis.acquireSessionLock(accountId, serverId, sessionToken))) {
      return {
        status: STATUS_ALREADY_ONLINE,
        message: 'Account is already connected',
        accountId: '',
        sessionToken: '',
      };
    }

    return {
      status: STATUS_OK,
      message: 'Account registered',
      accountId,
      sessionToken,
    };
  }

  async login({ username, password, ipAddress, serverId }: Credentials) {
    const res = await this.db.query<{ id: string; password_hash: string }>(
      'SELECT id, password_hash FROM accounts WHERE lower(username) = lower($1)',
      [username],
    );

    if (res.rowCount === 0) {
      return {
        status: STATUS_INVALID_CREDENTIALS,
        message: 'Invalid username or password',
        accountId: '',
        sessionToken: '',
      };
    }

    const account = res.rows[0];
    const valid = await argon2.verify(account.password_hash, password);
    if (!valid) {
      return {
        status: STATUS_INVALID_CREDENTIALS,
        message: 'Invalid username or password',
        accountId: '',
        sessionToken: '',
      };
    }

    const sessionToken = randomUUID();
    const locked = await this.redis.acquireSessionLock(
      account.id,
      serverId,
      sessionToken,
    );
    if (!locked) {
      return {
        status: STATUS_ALREADY_ONLINE,
        message: 'Account is already connected',
        accountId: '',
        sessionToken: '',
      };
    }

    await this.db.query(
      'UPDATE accounts SET last_ip = $1::inet, updated_at = NOW() WHERE id = $2',
      [ipAddress || null, account.id],
    );

    return {
      status: STATUS_OK,
      message: 'Authenticated',
      accountId: account.id,
      sessionToken,
    };
  }

  async logout(accountId: string, sessionToken: string) {
    await this.redis.releaseSessionLock(accountId, sessionToken);
    return { ok: true };
  }

  async heartbeat(sessions: { accountId: string; sessionToken: string }[]) {
    const lostAccountIds: string[] = [];
    await Promise.all(
      sessions.map(async ({ accountId, sessionToken }) => {
        if (!(await this.redis.refreshSessionLock(accountId, sessionToken))) {
          lostAccountIds.push(accountId);
        }
      }),
    );
    return { lostAccountIds };
  }

  async resetSessions(serverId: string) {
    return { released: await this.redis.releaseServerSessions(serverId) };
  }
}
