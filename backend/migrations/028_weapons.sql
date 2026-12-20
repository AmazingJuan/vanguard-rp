-- Every weapon is one of a kind. Its item key ends in its serial number ("weapon:pistol:VG-000001"), so it is
-- carried, dropped and stored like anything else; what only it has (the bullets inside) is here, wherever it is.
-- Rows are never deleted: the serial number of a lost weapon can still be looked up.
CREATE SEQUENCE weapon_serial;
CREATE TABLE weapons (
    item TEXT PRIMARY KEY,
    rounds INTEGER NOT NULL DEFAULT 0 CHECK (rounds >= 0),
    -- Magazines loaded so far. A count of bullets from before the last one is old news.
    loads INTEGER NOT NULL DEFAULT 0,
    created_by UUID REFERENCES characters(id) ON DELETE SET NULL,
    created_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

-- Not everything lies on the ground for the same time.
ALTER TABLE ground_items ADD COLUMN expires_at TIMESTAMPTZ NOT NULL DEFAULT NOW() + INTERVAL '1 hour';
UPDATE ground_items SET expires_at = dropped_at + INTERVAL '1 hour';
