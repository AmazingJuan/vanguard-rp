import { Injectable } from '@nestjs/common';
import { Rejected } from '../common/rejected';
import { Status } from '../common/status';
import { DatabaseService } from '../infrastructure/database.service';
import { SessionService } from './session.service';

export const UUID = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/i;

/// Who is asking: the fields every in-game request carries.
export interface Caller {
  accountId: string;
  sessionToken: string;
  characterId: string;
}

export interface Character {
  id: string;
  accountId: string;
  staffLevel: number;
}

@Injectable()
export class CallerService {
  constructor(
    private readonly db: DatabaseService,
    private readonly sessions: SessionService,
  ) {}

  /// The caller's session must be live and the character theirs.
  async require(caller: Caller): Promise<Character> {
    if (!(await this.sessions.holds(caller.accountId, caller.sessionToken))) {
      throw new Rejected(Status.SESSION_INVALID, 'Sesión no válida');
    }
    const character = await this.find(caller.characterId);
    if (character?.accountId !== caller.accountId) {
      throw new Rejected(Status.NOT_FOUND, 'Personaje no encontrado');
    }
    return character;
  }

  async find(characterId: string): Promise<Character | null> {
    if (!UUID.test(characterId)) return null;
    const res = await this.db.query<{ account_id: string; staff_level: number }>(
      `SELECT c.account_id, a.staff_level
       FROM characters c JOIN accounts a ON a.id = c.account_id WHERE c.id = $1`,
      [characterId],
    );
    const row = res.rows[0];
    return row ? { id: characterId, accountId: row.account_id, staffLevel: row.staff_level } : null;
  }
}
