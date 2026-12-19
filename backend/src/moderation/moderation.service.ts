import { Injectable } from '@nestjs/common';
import { Caller, CallerService, Character } from '../auth/caller.service';
import { MAX_BAN_HOURS } from '../admin/admin.rules';
import { RateLimiter } from '../common/rate-limiter';
import { Rejected, refusal } from '../common/rejected';
import { Status } from '../common/status';
import { DatabaseService } from '../infrastructure/database.service';
import { MODERATOR, OWNER, SANCTIONER, cleanReason, outranks } from './moderation.rules';

export interface ModerationRequest extends Caller {
  targetCharacterId: string;
  name: string;
  reason: string;
  number: number;
}

interface Account {
  id: string;
  username: string;
  staff_level: number;
}

@Injectable()
export class ModerationService {
  private readonly reports = new RateLimiter(3, 5 * 60 * 1000);
  private readonly bugReports = new RateLimiter(5, 10 * 60 * 1000);

  constructor(
    private readonly db: DatabaseService,
    private readonly callers: CallerService,
  ) {}

  report(req: ModerationRequest) {
    return this.answer(async () => {
      const me = await this.callers.require(req);
      const target = await this.callers.find(req.targetCharacterId);
      if (!target) throw new Rejected(Status.NOT_FOUND, 'Personaje no encontrado');
      if (target.accountId === me.accountId) throw new Rejected(Status.VALIDATION_ERROR, 'No puedes reportarte');
      const reason = this.reasonOf(req);
      if (!this.reports.attempt(me.accountId)) {
        throw new Rejected(Status.TOO_MANY_ATTEMPTS, 'Ya enviaste varios reportes: espera unos minutos');
      }
      const added = await this.db.query(
        `INSERT INTO reports (reporter_character_id, target_character_id, reason) VALUES ($1, $2, $3)
         ON CONFLICT (reporter_character_id, target_character_id) WHERE closed_at IS NULL DO NOTHING`,
        [me.id, target.id, reason],
      );
      if (!added.rowCount) throw new Rejected(Status.ALREADY_EXISTS, 'Ya tienes un reporte abierto sobre esa persona');
      const names = await this.db.query<{ name: string }>('SELECT name FROM characters WHERE id = $1', [target.id]);
      return {
        staffAccountIds: await this.onlineStaff(),
        notice: `[Reporte] sobre ${names.rows[0].name}: ${reason}. Mira /reportes`,
      };
    });
  }

  async openReports(req: ModerationRequest) {
    try {
      await this.staff(req, MODERATOR);
      const res = await this.db.query<{
        id: number; reporter: string; target: string; target_character_id: string; reason: string; minutes: string;
      }>(
        `SELECT r.id, a.name AS reporter, b.name AS target, r.target_character_id, r.reason,
                FLOOR(EXTRACT(EPOCH FROM NOW() - r.created_at) / 60) AS minutes
         FROM reports r
         JOIN characters a ON a.id = r.reporter_character_id
         JOIN characters b ON b.id = r.target_character_id
         WHERE r.closed_at IS NULL ORDER BY r.id LIMIT 15`,
      );
      return {
        status: Status.OK,
        message: '',
        reports: res.rows.map((r) => ({
          id: r.id,
          reporter: r.reporter,
          target: r.target,
          targetCharacterId: r.target_character_id,
          reason: r.reason,
          minutesAgo: Number(r.minutes),
        })),
      };
    } catch (err) {
      return refusal(err);
    }
  }

  closeReport(req: ModerationRequest) {
    return this.answer(async () => {
      const me = await this.staff(req, MODERATOR);
      const res = await this.db.query<{ target_character_id: string }>(
        `UPDATE reports SET closed_at = NOW(), closed_by_character_id = $2
         WHERE id = $1 AND closed_at IS NULL RETURNING target_character_id`,
        [req.number, me.id],
      );
      if (!res.rows[0]) throw new Rejected(Status.NOT_FOUND, 'Ese reporte ya estaba cerrado');
      await this.audit('REPORT_CLOSED', me.id, res.rows[0].target_character_id, { report: req.number });
      return {};
    });
  }

  watch(req: ModerationRequest) {
    return this.answer(async () => {
      const me = await this.staff(req, MODERATOR);
      const account = await this.account(req.name);
      const reason = this.reasonOf(req);
      await this.db.query(
        `INSERT INTO watchlist (account_id, reason, added_by_character_id) VALUES ($1, $2, $3)
         ON CONFLICT (account_id) DO UPDATE SET reason = EXCLUDED.reason,
           added_by_character_id = EXCLUDED.added_by_character_id, added_at = NOW()`,
        [account.id, reason, me.id],
      );
      await this.auditAccount('WATCH', me.id, account, { reason });
      return { lines: [`${account.username} queda en vigilancia.`] };
    });
  }

  unwatch(req: ModerationRequest) {
    return this.answer(async () => {
      const me = await this.staff(req, MODERATOR);
      const account = await this.account(req.name);
      const res = await this.db.query('DELETE FROM watchlist WHERE account_id = $1', [account.id]);
      if (!res.rowCount) throw new Rejected(Status.NOT_FOUND, 'No estaba en vigilancia');
      await this.auditAccount('UNWATCH', me.id, account, {});
      return { lines: [`${account.username} ya no está en vigilancia.`] };
    });
  }

  watchlist(req: ModerationRequest) {
    return this.answer(async () => {
      await this.staff(req, MODERATOR);
      const res = await this.db.query<{ username: string; reason: string }>(
        `SELECT a.username, w.reason FROM watchlist w JOIN accounts a ON a.id = w.account_id
         ORDER BY w.added_at DESC LIMIT 15`,
      );
      return { lines: res.rows.map((r) => `${r.username}: ${r.reason}`) };
    });
  }

  /// Sanctions and catches of one account, newest first.
  history(req: ModerationRequest) {
    return this.answer(async () => {
      await this.staff(req, MODERATOR);
      const account = await this.account(req.name);
      const res = await this.db.query<{ day: string; event_type: string; reason: string | null }>(
        `SELECT TO_CHAR(l.created_at, 'DD/MM HH24:MI') AS day, l.event_type,
                COALESCE(l.metadata->>'reason', l.metadata->>'detail') AS reason
         FROM audit_logs l
         WHERE (l.target_character_id IN (SELECT id FROM characters WHERE account_id = $1)
                OR l.metadata->>'accountId' = $1::text)
           AND l.event_type IN ('ADMIN_KICK', 'ADMIN_BAN', 'BAN', 'UNBAN', 'ANTICHEAT', 'WATCH')
         ORDER BY l.created_at DESC LIMIT 15`,
        [account.id],
      );
      return { lines: res.rows.map((r) => `${r.day} ${r.event_type}${r.reason ? `: ${r.reason}` : ''}`) };
    });
  }

  /// By name, so it works on someone who already left. It also ends their session.
  ban(req: ModerationRequest) {
    return this.answer(async () => {
      const me = await this.staff(req, SANCTIONER);
      const account = await this.account(req.name);
      this.require(outranks(me.staffLevel, SANCTIONER, account.staff_level));
      const reason = this.reasonOf(req);
      if (!(req.number >= 1 && req.number <= MAX_BAN_HOURS)) {
        throw new Rejected(Status.VALIDATION_ERROR, `Las horas deben estar entre 1 y ${MAX_BAN_HOURS}`);
      }
      await this.db.query('UPDATE accounts SET ban_until = NOW() + make_interval(hours => $2) WHERE id = $1', [
        account.id,
        req.number,
      ]);
      await this.db.query('DELETE FROM sessions WHERE account_id = $1', [account.id]);
      await this.auditAccount('BAN', me.id, account, { reason, banHours: req.number });
      return { lines: [`${account.username} queda suspendida ${req.number} h.`] };
    });
  }

  unban(req: ModerationRequest) {
    return this.answer(async () => {
      const me = await this.staff(req, SANCTIONER);
      const account = await this.account(req.name);
      const res = await this.db.query('UPDATE accounts SET ban_until = NULL WHERE id = $1 AND ban_until > NOW()', [
        account.id,
      ]);
      if (!res.rowCount) throw new Rejected(Status.NOT_FOUND, 'Esa cuenta no está suspendida');
      await this.auditAccount('UNBAN', me.id, account, {});
      return { lines: [`${account.username} puede volver a entrar.`] };
    });
  }

  setStaffLevel(req: ModerationRequest) {
    return this.answer(async () => {
      const me = await this.staff(req, OWNER);
      const account = await this.account(req.name);
      this.require(outranks(me.staffLevel, OWNER, account.staff_level));
      if (!(req.number >= 0 && req.number <= OWNER)) {
        throw new Rejected(Status.VALIDATION_ERROR, `El rango va de 0 a ${OWNER}`);
      }
      await this.db.query('UPDATE accounts SET staff_level = $2 WHERE id = $1', [account.id, req.number]);
      await this.auditAccount('STAFF_LEVEL', me.id, account, { level: req.number });
      return { lines: [`${account.username} ahora tiene rango ${req.number}.`] };
    });
  }

  arrived(req: ModerationRequest) {
    return this.answer(async () => {
      const me = await this.callers.require(req);
      const res = await this.db.query<{ username: string; reason: string }>(
        `SELECT a.username, w.reason FROM watchlist w JOIN accounts a ON a.id = w.account_id WHERE a.id = $1`,
        [me.accountId],
      );
      if (!res.rows[0]) return {};
      return {
        staffAccountIds: await this.onlineStaff(),
        notice: `[Vigilancia] entró ${res.rows[0].username}: ${res.rows[0].reason}`,
      };
    });
  }

  bug(req: ModerationRequest) {
    return this.answer(async () => {
      const me = await this.callers.require(req);
      const text = this.reasonOf(req);
      if (!this.bugReports.attempt(me.accountId)) {
        throw new Rejected(Status.TOO_MANY_ATTEMPTS, 'Espera unos minutos antes de enviar otro');
      }
      await this.db.query('INSERT INTO bug_reports (character_id, text) VALUES ($1, $2)', [me.id, text]);
      return { lines: ['Gracias: el fallo quedó anotado.'] };
    });
  }

  bugs(req: ModerationRequest) {
    return this.answer(async () => {
      await this.staff(req, MODERATOR);
      const res = await this.db.query<{ id: number; name: string | null; text: string }>(
        `SELECT b.id, c.name, b.text FROM bug_reports b LEFT JOIN characters c ON c.id = b.character_id
         ORDER BY b.id DESC LIMIT 10`,
      );
      return { lines: res.rows.map((r) => `#${r.id} ${r.name ?? '?'}: ${r.text}`) };
    });
  }

  private async answer(work: () => Promise<object>) {
    try {
      return { status: Status.OK, message: '', ...(await work()) };
    } catch (err) {
      return refusal(err);
    }
  }

  private async staff(req: ModerationRequest, level: number): Promise<Character> {
    const me = await this.callers.require(req);
    if (me.staffLevel < level) throw new Rejected(Status.FORBIDDEN, 'No tienes permiso');
    return me;
  }

  private require(denial: string | null) {
    if (denial) throw new Rejected(Status.FORBIDDEN, denial);
  }

  private reasonOf(req: ModerationRequest) {
    const reason = cleanReason(req.reason);
    if (!reason) throw new Rejected(Status.VALIDATION_ERROR, 'Indica el motivo');
    return reason;
  }

  /// By account name or by the name of one of its characters.
  private async account(name: string): Promise<Account> {
    const res = await this.db.query<Account>(
      `SELECT id, username, staff_level FROM accounts WHERE lower(username) = lower($1)
       UNION ALL
       SELECT a.id, a.username, a.staff_level FROM accounts a JOIN characters c ON c.account_id = a.id
       WHERE lower(c.name) = lower($1)
       LIMIT 1`,
      [name.trim()],
    );
    if (!res.rows[0]) throw new Rejected(Status.NOT_FOUND, 'No hay nadie con ese nombre');
    return res.rows[0];
  }

  private async onlineStaff() {
    const res = await this.db.query<{ id: string }>(
      `SELECT a.id FROM accounts a JOIN sessions s ON s.account_id = a.id
       WHERE a.staff_level > 0 AND s.expires_at > NOW()`,
    );
    return res.rows.map((r) => r.id);
  }

  private audit(event: string, actor: string, target: string | null, metadata: object) {
    return this.db.query(
      `INSERT INTO audit_logs (event_type, actor_character_id, target_character_id, metadata) VALUES ($1, $2, $3, $4)`,
      [event, actor, target, JSON.stringify(metadata)],
    );
  }

  /// Sanctions belong to the account, which may have several characters or none.
  private auditAccount(event: string, actor: string, account: Account, metadata: object) {
    return this.audit(event, actor, null, { ...metadata, accountId: account.id });
  }
}
