import { Injectable } from '@nestjs/common';
import { PoolClient } from 'pg';
import { Caller, CallerService } from '../auth/caller.service';
import { Rejected, refusal } from '../common/rejected';
import { Status } from '../common/status';
import { DatabaseService } from '../infrastructure/database.service';
import { charge, lockBalances } from './ledger';

export const MAX_TRANSFER = 1_000_000;
export const MEDICAL_FEE = 100;
const GRANT_LEVEL = 3;

export type { Caller };

export interface Transfer extends Caller {
  targetCharacterId: string;
  amount: number | string;
  idempotencyKey: string;
}

@Injectable()
export class EconomyService {
  constructor(
    private readonly db: DatabaseService,
    private readonly callers: CallerService,
  ) {}

  async balance(caller: Caller) {
    try {
      await this.callers.require(caller);
    } catch (err) {
      return refusal(err);
    }
    const res = await this.db.query<{ cash: string; bank_balance: string }>(
      'SELECT cash, bank_balance FROM characters WHERE id = $1',
      [caller.characterId],
    );
    return { status: Status.OK, cash: Number(res.rows[0].cash), bankBalance: Number(res.rows[0].bank_balance) };
  }

  /// Nobody is left without a respawn: those who cannot pay give what they have.
  async chargeDeath(req: Caller & { idempotencyKey: string }) {
    try {
      const who = await this.callers.require(req);
      if (!req.idempotencyKey) throw new Rejected(Status.VALIDATION_ERROR, 'Falta la clave de la operación');
      return await this.db.withTransaction(async (client) => {
        let balances = await lockBalances(client, who.id);
        const done = await client.query('SELECT 1 FROM money_movements WHERE idempotency_key = $1', [
          req.idempotencyKey,
        ]);
        const charged = done.rows.length ? 0 : Math.min(MEDICAL_FEE, balances.cash + balances.bank);
        if (charged > 0) balances = await charge(client, who.id, charged, 'medical_fee', req.idempotencyKey);
        return { status: Status.OK, charged, cash: balances.cash };
      });
    } catch (err) {
      return refusal(err);
    }
  }

  pay(req: Transfer) {
    return this.transfer(req, 'payment');
  }

  grant(req: Transfer) {
    return this.transfer(req, 'staff_grant');
  }

  private async transfer(req: Transfer, reason: 'payment' | 'staff_grant') {
    try {
      const actor = await this.callers.require(req);
      const amount = Number(req.amount);
      if (!Number.isInteger(amount) || amount < 1 || amount > MAX_TRANSFER) {
        throw new Rejected(Status.VALIDATION_ERROR, `La cantidad debe estar entre 1 y ${MAX_TRANSFER}`);
      }
      if (!req.idempotencyKey) throw new Rejected(Status.VALIDATION_ERROR, 'Falta la clave de la operación');
      const target = await this.callers.find(req.targetCharacterId);
      if (!target) throw new Rejected(Status.NOT_FOUND, 'Personaje no encontrado');

      const from = reason === 'payment' ? req.characterId : null;
      if (reason === 'staff_grant' && actor.staffLevel < GRANT_LEVEL) {
        throw new Rejected(Status.FORBIDDEN, 'No tienes permiso');
      }
      if (reason === 'payment' && target.accountId === req.accountId) {
        throw new Rejected(Status.FORBIDDEN, 'No puedes pagarte a ti');
      }

      const balances = await this.db.withTransaction(async (client) => {
        await this.move(client, { ...req, from, amount, reason });
        const res = await client.query<{ id: string; cash: string }>(
          'SELECT id, cash FROM characters WHERE id = ANY($1)',
          [[req.characterId, req.targetCharacterId]],
        );
        return new Map(res.rows.map((r) => [r.id, Number(r.cash)]));
      });
      return {
        status: Status.OK,
        message: '',
        cash: balances.get(req.characterId),
        targetCash: balances.get(req.targetCharacterId),
      };
    } catch (err) {
      return refusal(err);
    }
  }

  /// Ledger row and balances change together, or nothing does.
  private async move(
    client: PoolClient,
    m: { idempotencyKey: string; from: string | null; targetCharacterId: string; amount: number; reason: string; characterId: string },
  ) {
    // Lock the characters before anything else: the ledger's foreign keys take weaker
    // locks on them, and upgrading those later deadlocks. Fixed order for the same reason.
    await client.query('SELECT 1 FROM characters WHERE id = ANY($1) ORDER BY id FOR NO KEY UPDATE', [
      [m.from, m.targetCharacterId].filter(Boolean),
    ]);
    const inserted = await client.query(
      `INSERT INTO money_movements
         (idempotency_key, from_character_id, from_wallet, to_character_id, to_wallet, amount, reason, actor_character_id)
       VALUES ($1, $2, $3, $4, 'cash', $5, $6, $7)
       ON CONFLICT (idempotency_key) DO NOTHING`,
      [m.idempotencyKey, m.from, m.from && 'cash', m.targetCharacterId, m.amount, m.reason, m.characterId],
    );
    if (inserted.rowCount === 0) {
      const same = await client.query(
        `SELECT 1 FROM money_movements
         WHERE idempotency_key = $1 AND to_character_id = $2 AND amount = $3 AND actor_character_id = $4`,
        [m.idempotencyKey, m.targetCharacterId, m.amount, m.characterId],
      );
      if (same.rows.length === 0) throw new Rejected(Status.VALIDATION_ERROR, 'Clave de operación repetida');
      return; // already applied
    }

    if (m.from) {
      const debit = await client.query(
        'UPDATE characters SET cash = cash - $2 WHERE id = $1 AND cash >= $2',
        [m.from, m.amount],
      );
      if (debit.rowCount === 0) throw new Rejected(Status.INSUFFICIENT_FUNDS, 'No tienes suficiente efectivo');
    }
    await client.query('UPDATE characters SET cash = cash + $2 WHERE id = $1', [m.targetCharacterId, m.amount]);
  }
}
