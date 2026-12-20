import { Injectable } from '@nestjs/common';
import { DatabaseService } from '../infrastructure/database.service';

/// The game server renews its sessions every 30 s (see Heartbeat).
export const SESSION_TTL_SECONDS = Number(process.env.SESSION_TTL_SECONDS ?? 90);

const UUID = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/i;
const EXPIRY = `NOW() + make_interval(secs => ${SESSION_TTL_SECONDS})`;

/// Whoever leaves also leaves their job: the rest of the crew goes on without them.
const ENDING = (which: string) => `
  WITH gone AS (DELETE FROM sessions WHERE ${which} RETURNING account_id),
       quit AS (DELETE FROM work_crew w USING characters c, gone
                WHERE c.id = w.character_id AND c.account_id = gone.account_id)
  SELECT COUNT(*)::int AS released FROM gone`;

/// One live session per account, so nobody can be connected twice.
@Injectable()
export class SessionService {
  constructor(private readonly db: DatabaseService) {}

  /// Takes the account's session unless another one is still alive.
  async acquire(accountId: string, serverId: string, token: string): Promise<boolean> {
    const res = await this.db.query(
      `INSERT INTO sessions (account_id, server_id, token, expires_at)
       VALUES ($1, $2, $3, ${EXPIRY})
       ON CONFLICT (account_id) DO UPDATE
       SET server_id = EXCLUDED.server_id, token = EXCLUDED.token, expires_at = EXCLUDED.expires_at
       WHERE sessions.expires_at < NOW()`,
      [accountId, serverId, token],
    );
    return res.rowCount === 1;
  }

  async holds(accountId: string, token: string): Promise<boolean> {
    if (!UUID.test(accountId) || !token) return false;
    const res = await this.db.query(
      'SELECT 1 FROM sessions WHERE account_id = $1 AND token = $2 AND expires_at > NOW()',
      [accountId, token],
    );
    return res.rows.length > 0;
  }

  async refresh(accountId: string, token: string): Promise<boolean> {
    if (!UUID.test(accountId)) return false;
    const res = await this.db.query(
      `UPDATE sessions SET expires_at = ${EXPIRY}
       WHERE account_id = $1 AND token = $2 AND expires_at > NOW()`,
      [accountId, token],
    );
    return res.rowCount === 1;
  }

  async release(accountId: string, token: string): Promise<void> {
    if (!UUID.test(accountId)) return;
    await this.db.query(ENDING('account_id = $1 AND token = $2'), [accountId, token]);
  }

  async releaseServer(serverId: string): Promise<number> {
    const res = await this.db.query<{ released: number }>(ENDING('server_id = $1'), [serverId]);
    return res.rows[0].released;
  }
}
