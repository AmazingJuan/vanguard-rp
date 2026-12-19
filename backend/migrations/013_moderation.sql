CREATE TABLE reports (
    id SERIAL PRIMARY KEY,
    reporter_character_id UUID NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
    target_character_id UUID NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
    reason TEXT NOT NULL,
    created_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
    closed_at TIMESTAMPTZ,
    closed_by_character_id UUID REFERENCES characters(id) ON DELETE SET NULL
);
-- One open report per pair: repeating it does not fill the queue.
CREATE UNIQUE INDEX idx_reports_open ON reports(reporter_character_id, target_character_id) WHERE closed_at IS NULL;

CREATE TABLE watchlist (
    account_id UUID PRIMARY KEY REFERENCES accounts(id) ON DELETE CASCADE,
    reason TEXT NOT NULL,
    added_by_character_id UUID REFERENCES characters(id) ON DELETE SET NULL,
    added_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);
