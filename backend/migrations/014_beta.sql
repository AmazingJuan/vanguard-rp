CREATE TABLE bug_reports (
    id SERIAL PRIMARY KEY,
    character_id UUID REFERENCES characters(id) ON DELETE SET NULL,
    text TEXT NOT NULL,
    created_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

-- One row per time someone comes in: how many return the next day is what
-- decides when to open the server.
CREATE TABLE logins (
    account_id UUID NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
    at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);
CREATE INDEX idx_logins_account ON logins(account_id, at);
