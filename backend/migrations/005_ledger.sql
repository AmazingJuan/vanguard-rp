-- Every change of money is a row here; balances are the sum of the movements.
-- A NULL side means money entering or leaving the game.
CREATE TABLE money_movements (
    id BIGSERIAL PRIMARY KEY,
    idempotency_key TEXT UNIQUE,
    from_character_id UUID REFERENCES characters(id) ON DELETE SET NULL,
    from_wallet TEXT CHECK (from_wallet IN ('cash', 'bank')),
    to_character_id UUID REFERENCES characters(id) ON DELETE SET NULL,
    to_wallet TEXT CHECK (to_wallet IN ('cash', 'bank')),
    amount BIGINT NOT NULL CHECK (amount > 0),
    reason TEXT NOT NULL,
    actor_character_id UUID REFERENCES characters(id) ON DELETE SET NULL,
    created_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
    CHECK (from_wallet IS NOT NULL OR to_wallet IS NOT NULL)
);

CREATE INDEX idx_money_movements_from ON money_movements(from_character_id);
CREATE INDEX idx_money_movements_to ON money_movements(to_character_id);

-- Characters that already exist get their current balances as opening entries.
INSERT INTO money_movements (to_character_id, to_wallet, amount, reason)
SELECT id, 'cash', cash, 'opening_balance' FROM characters WHERE cash > 0
UNION ALL
SELECT id, 'bank', bank_balance, 'opening_balance' FROM characters WHERE bank_balance > 0;

-- New characters start with money, so that money is recorded as well.
CREATE FUNCTION record_starting_money() RETURNS trigger AS $$
BEGIN
    INSERT INTO money_movements (to_character_id, to_wallet, amount, reason)
    SELECT NEW.id, w.wallet, w.amount, 'new_character'
    FROM (VALUES ('cash', NEW.cash), ('bank', NEW.bank_balance)) AS w(wallet, amount)
    WHERE w.amount > 0;
    RETURN NEW;
END $$ LANGUAGE plpgsql;

CREATE TRIGGER characters_starting_money AFTER INSERT ON characters
    FOR EACH ROW EXECUTE FUNCTION record_starting_money();
