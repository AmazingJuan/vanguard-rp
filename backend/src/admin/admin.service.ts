import { Injectable } from '@nestjs/common';
import { CallerService } from '../auth/caller.service';
import { SessionService } from '../auth/session.service';
import { Status } from '../common/status';
import { DatabaseService } from '../infrastructure/database.service';
import { Action, denialReason } from './admin.rules';

export interface AuthorizeRequest {
  accountId: string;
  sessionToken: string;
  characterId: string;
  action: Action | string;
  targetCharacterId: string;
  reason: string;
  banHours: number;
}

export interface CheatRequest {
  accountId: string;
  characterId: string;
  kind: string;
  detail: string;
}

@Injectable()
export class AdminService {
  constructor(
    private readonly db: DatabaseService,
    private readonly sessions: SessionService,
    private readonly callers: CallerService,
  ) {}

  async reportCheat(req: CheatRequest) {
    const target = await this.callers.find(req.characterId);
    if (target && target.accountId === req.accountId) {
      await this.db.query(
        `INSERT INTO audit_logs (event_type, target_character_id, metadata) VALUES ('ANTICHEAT', $1, $2)`,
        [req.characterId, JSON.stringify({ kind: req.kind.slice(0, 32), detail: req.detail.slice(0, 200) })],
      );
    }
    return { staffAccountIds: await this.onlineStaff() };
  }

  private async onlineStaff() {
    const res = await this.db.query<{ id: string }>(
      `SELECT a.id FROM accounts a JOIN sessions s ON s.account_id = a.id
       WHERE a.staff_level > 0 AND s.expires_at > NOW()`,
    );
    return res.rows.map((r) => r.id);
  }

  async authorize(req: AuthorizeRequest) {
    if (!(await this.sessions.holds(req.accountId, req.sessionToken))) {
      return { status: Status.SESSION_INVALID, message: 'Sesión no válida' };
    }
    const actor = await this.callers.find(req.characterId);
    const target = await this.callers.find(req.targetCharacterId);
    if (!actor || actor.accountId !== req.accountId || !target) {
      return { status: Status.NOT_FOUND, message: 'Personaje no encontrado' };
    }

    const action = actionOf(req.action);
    const denial = denialReason({
      action,
      actorLevel: actor.staffLevel,
      targetLevel: target.staffLevel,
      self: actor.accountId === target.accountId,
      reason: req.reason,
      banHours: req.banHours,
    });
    if (denial) return { status: Status.FORBIDDEN, message: denial };

    // The ban and its audit record are written together or not at all.
    await this.db.withTransaction(async (client) => {
      if (action === Action.BAN) {
        await client.query(
          `UPDATE accounts SET ban_until = NOW() + make_interval(hours => $2) WHERE id = $1`,
          [target.accountId, req.banHours],
        );
      }
      await client.query(
        `INSERT INTO audit_logs (event_type, actor_character_id, target_character_id, metadata)
         VALUES ($1, $2, $3, $4)`,
        [
          `ADMIN_${Action[action]}`,
          req.characterId,
          req.targetCharacterId,
          JSON.stringify({ reason: req.reason, banHours: req.banHours }),
        ],
      );
    });
    return { status: Status.OK, message: '' };
  }
}

/// The gRPC loader may deliver enums as numbers or as their proto names.
function actionOf(value: Action | string): Action {
  return typeof value === 'number' ? value : Action[value.replace('ACTION_', '') as keyof typeof Action];
}
