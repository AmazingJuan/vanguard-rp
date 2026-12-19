import { PoolClient } from 'pg';
import { Rejected } from '../common/rejected';
import { Status } from '../common/status';

/// Money leaving or entering the game. Call both inside a transaction, before
/// writing anything that references the character (see EconomyService.move).

export interface Balances {
  cash: number;
  bank: number;
}

export async function lockBalances(client: PoolClient, characterId: string): Promise<Balances> {
  const res = await client.query<{ cash: string; bank_balance: string }>(
    'SELECT cash, bank_balance FROM characters WHERE id = $1 FOR NO KEY UPDATE',
    [characterId],
  );
  if (!res.rows[0]) throw new Rejected(Status.NOT_FOUND, 'Personaje no encontrado');
  return { cash: Number(res.rows[0].cash), bank: Number(res.rows[0].bank_balance) };
}

/// Takes `amount` out of the game, from cash first and the bank for the rest.
export async function charge(
  client: PoolClient,
  characterId: string,
  amount: number,
  reason: string,
  idempotencyKey: string | null = null,
): Promise<Balances> {
  const balances = await lockBalances(client, characterId);
  if (balances.cash + balances.bank < amount) {
    throw new Rejected(Status.INSUFFICIENT_FUNDS, `No te alcanza: cuesta $${amount}`);
  }
  const cash = Math.min(balances.cash, amount);
  let key = idempotencyKey; // on the first row only: keys are unique
  for (const [wallet, part] of [['cash', cash], ['bank', amount - cash]] as const) {
    if (part === 0) continue;
    await client.query(
      `INSERT INTO money_movements (from_character_id, from_wallet, amount, reason, actor_character_id, idempotency_key)
       VALUES ($1, $2, $3, $4, $1, $5)`,
      [characterId, wallet, part, reason, key],
    );
    key = null;
  }
  await client.query(
    'UPDATE characters SET cash = cash - $2, bank_balance = bank_balance - $3 WHERE id = $1',
    [characterId, cash, amount - cash],
  );
  return { cash: balances.cash - cash, bank: balances.bank - (amount - cash) };
}

/// Brings `amount` into the game as cash.
export async function reward(
  client: PoolClient,
  characterId: string,
  amount: number,
  reason: string,
): Promise<Balances> {
  const balances = await lockBalances(client, characterId);
  await client.query(
    `INSERT INTO money_movements (to_character_id, to_wallet, amount, reason, actor_character_id)
     VALUES ($1, 'cash', $2, $3, $1)`,
    [characterId, amount, reason],
  );
  await client.query('UPDATE characters SET cash = cash + $2 WHERE id = $1', [characterId, amount]);
  return { ...balances, cash: balances.cash + amount };
}
