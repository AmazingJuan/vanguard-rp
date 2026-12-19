import { PoolClient } from 'pg';

/// Things a character has done. Missions, levels and the board are built on them.
export type FactKind = 'delivery' | 'freight' | 'packing' | 'fish' | 'fish_sold' | 'food_bought';

export interface FactDetails {
  /// Units done (fish, crates), not money.
  amount?: number;
  at?: { x: number; y: number };
}

/// Notes a finished action. Call it inside the transaction of the action, after
/// locking the character: if the action is undone, so is the fact.
export async function record(
  client: PoolClient,
  characterId: string,
  kind: FactKind,
  { amount = 1, at }: FactDetails = {},
): Promise<void> {
  await client.query('INSERT INTO facts (character_id, kind, amount, x, y) VALUES ($1, $2, $3, $4, $5)', [
    characterId,
    kind,
    amount,
    at?.x ?? null,
    at?.y ?? null,
  ]);
}
