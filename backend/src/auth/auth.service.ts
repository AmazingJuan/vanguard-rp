import { Injectable } from '@nestjs/common';
import * as argon2 from 'argon2';
import { randomUUID } from 'crypto';
import { DatabaseService } from '../infrastructure/database.service';
import { SessionService } from './session.service';
import { Status } from '../common/status';
import { RateLimiter } from '../common/rate-limiter';

// Characters SA-MP accepts in a nickname.
const USERNAME_REGEX = /^[A-Za-z0-9_\[\]().$@=]{3,24}$/;
const MIN_PASSWORD_LENGTH = 6;
const MAX_PASSWORD_LENGTH = 64;

const FIVE_MINUTES = 5 * 60 * 1000;
const ONE_HOUR = 60 * 60 * 1000;

const failure = (status: Status, message: string) => ({
  status,
  message,
  accountId: '',
  sessionToken: '',
});

export interface Credentials {
  username: string;
  password: string;
  ipAddress: string;
  serverId: string;
}

@Injectable()
export class AuthService {
  private readonly loginsByAccount = new RateLimiter(5, FIVE_MINUTES);
  private readonly loginsByIp = new RateLimiter(30, FIVE_MINUTES);
  private readonly registrationsByIp = new RateLimiter(10, ONE_HOUR);

  constructor(
    private readonly db: DatabaseService,
    private readonly sessions: SessionService,
  ) {}

  async accountExists(username: string) {
    const res = await this.db.query(
      'SELECT 1 FROM accounts WHERE lower(username) = lower($1)',
      [username],
    );
    return { exists: res.rows.length > 0 };
  }

  async register({ username, password, ipAddress, serverId }: Credentials) {
    if (!USERNAME_REGEX.test(username)) {
      return failure(Status.VALIDATION_ERROR, 'El nick debe tener de 3 a 24 caracteres sin espacios');
    }
    if (password.length < MIN_PASSWORD_LENGTH || password.length > MAX_PASSWORD_LENGTH) {
      return failure(
        Status.VALIDATION_ERROR,
        `La contraseña debe tener de ${MIN_PASSWORD_LENGTH} a ${MAX_PASSWORD_LENGTH} caracteres`,
      );
    }
    if (ipAddress && !this.registrationsByIp.attempt(ipAddress)) {
      return failure(Status.TOO_MANY_ATTEMPTS, 'Demasiados registros desde tu conexión');
    }

    const passwordHash = await argon2.hash(password, { type: argon2.argon2id });
    // Covers both the exact-name constraint and the case-insensitive index.
    const inserted = await this.db.query<{ id: string }>(
      `INSERT INTO accounts (username, password_hash, last_ip)
       VALUES ($1, $2, $3::inet)
       ON CONFLICT DO NOTHING
       RETURNING id`,
      [username, passwordHash, ipAddress || null],
    );
    if (inserted.rows.length === 0) {
      return failure(Status.ALREADY_EXISTS, 'Ese nick ya está registrado');
    }

    return this.openSession(inserted.rows[0].id, serverId);
  }

  async login({ username, password, ipAddress, serverId }: Credentials) {
    const key = username.toLowerCase();
    // Counted before checking the password, so parallel guesses cannot slip through.
    if (!this.loginsByAccount.attempt(key) || (ipAddress && !this.loginsByIp.attempt(ipAddress))) {
      return failure(Status.TOO_MANY_ATTEMPTS, 'Demasiados intentos. Espera unos minutos');
    }

    const res = await this.db.query<{ id: string; password_hash: string; banned: boolean }>(
      'SELECT id, password_hash, COALESCE(ban_until > NOW(), false) AS banned FROM accounts WHERE lower(username) = $1',
      [key],
    );
    const account = res.rows[0];
    if (!account || !(await argon2.verify(account.password_hash, password))) {
      return failure(Status.INVALID_CREDENTIALS, 'Contraseña incorrecta');
    }
    this.loginsByAccount.reset(key);
    // Only told after the right password, so bans cannot be probed by nick.
    if (account.banned) return failure(Status.BANNED, 'Esta cuenta está suspendida');

    const session = await this.openSession(account.id, serverId);
    if (session.status === Status.OK) {
      await this.db.query(
        'UPDATE accounts SET last_ip = $1::inet, updated_at = NOW() WHERE id = $2',
        [ipAddress || null, account.id],
      );
    }
    return session;
  }

  private async openSession(accountId: string, serverId: string) {
    const sessionToken = randomUUID();
    if (!(await this.sessions.acquire(accountId, serverId, sessionToken))) {
      return failure(Status.ALREADY_ONLINE, 'Esa cuenta ya está conectada');
    }
    await this.db.query('INSERT INTO logins (account_id) VALUES ($1)', [accountId]);
    return { status: Status.OK, message: '', accountId, sessionToken };
  }

  async logout(accountId: string, sessionToken: string) {
    await this.sessions.release(accountId, sessionToken);
    return { ok: true };
  }

  async heartbeat(sessions: { accountId: string; sessionToken: string }[]) {
    const lostAccountIds: string[] = [];
    await Promise.all(
      sessions.map(async ({ accountId, sessionToken }) => {
        if (!(await this.sessions.refresh(accountId, sessionToken))) {
          lostAccountIds.push(accountId);
        }
      }),
    );
    return { lostAccountIds };
  }

  async resetSessions(serverId: string) {
    return { released: await this.sessions.releaseServer(serverId) };
  }
}
