-- What characters have done: one row per finished action, written in the same
-- transaction that paid for it. Levels, missions and the board read from here.
CREATE TABLE facts (
    id BIGSERIAL PRIMARY KEY,
    character_id UUID NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
    kind TEXT NOT NULL,
    -- Units (fish, crates), never money.
    amount INTEGER NOT NULL DEFAULT 1 CHECK (amount > 0),
    -- Where it happened, when that is known: neighbourhoods will want it.
    x REAL,
    y REAL,
    created_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);
CREATE INDEX idx_facts_character ON facts(character_id, created_at);
