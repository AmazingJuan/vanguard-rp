CREATE EXTENSION IF NOT EXISTS "pgcrypto";

CREATE TABLE IF NOT EXISTS accounts (
    id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
    username VARCHAR(32) NOT NULL UNIQUE,
    password_hash TEXT NOT NULL,
    last_ip INET,
    ban_until TIMESTAMPTZ,
    created_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
    updated_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

CREATE TABLE IF NOT EXISTS characters (
    id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
    account_id UUID NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
    name VARCHAR(32) NOT NULL UNIQUE,
    skin_id INTEGER NOT NULL DEFAULT 26,
    cash BIGINT NOT NULL DEFAULT 500 CHECK (cash >= 0),
    bank_balance BIGINT NOT NULL DEFAULT 2000 CHECK (bank_balance >= 0),
    health REAL NOT NULL DEFAULT 100.0,
    armor REAL NOT NULL DEFAULT 0.0,
    pos_x REAL NOT NULL DEFAULT 1642.16,
    pos_y REAL NOT NULL DEFAULT -2335.01,
    pos_z REAL NOT NULL DEFAULT 13.54,
    angle REAL NOT NULL DEFAULT 0.0,
    interior INTEGER NOT NULL DEFAULT 0,
    virtual_world INTEGER NOT NULL DEFAULT 0,
    stats JSONB NOT NULL DEFAULT '{}'::jsonb,
    created_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
    updated_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

CREATE INDEX IF NOT EXISTS idx_characters_account_id ON characters(account_id);

CREATE TABLE IF NOT EXISTS audit_logs (
    id BIGSERIAL PRIMARY KEY,
    event_type VARCHAR(64) NOT NULL,
    actor_character_id UUID REFERENCES characters(id) ON DELETE SET NULL,
    target_character_id UUID REFERENCES characters(id) ON DELETE SET NULL,
    amount BIGINT,
    metadata JSONB NOT NULL DEFAULT '{}'::jsonb,
    created_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

CREATE INDEX IF NOT EXISTS idx_audit_logs_event_time ON audit_logs(event_type, created_at DESC);
