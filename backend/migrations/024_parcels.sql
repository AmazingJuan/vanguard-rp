-- Parcels have a kind, up to three stops, a condition, and a rush; cargo has a condition too.
-- Orders in progress when this runs stay valid: they are a normal parcel with one stop.
ALTER TABLE deliveries
    ADD COLUMN kind TEXT NOT NULL DEFAULT 'normal',
    -- The stops after the current one: [{ "name", "x", "y", "z" }].
    ADD COLUMN stops JSONB NOT NULL DEFAULT '[]',
    ADD COLUMN leg INTEGER NOT NULL DEFAULT 1,
    ADD COLUMN legs INTEGER NOT NULL DEFAULT 1,
    -- Urgent parcels: the extra falls to nothing at rush_until.
    ADD COLUMN rush_until TIMESTAMPTZ,
    ADD COLUMN rush_seconds INTEGER NOT NULL DEFAULT 0,
    ADD COLUMN condition INTEGER NOT NULL DEFAULT 100 CHECK (condition BETWEEN 0 AND 100),
    ADD COLUMN order_started_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
    ADD COLUMN metres REAL NOT NULL DEFAULT 0;
UPDATE deliveries SET order_started_at = started_at;

ALTER TABLE freights ADD COLUMN condition INTEGER NOT NULL DEFAULT 100 CHECK (condition BETWEEN 0 AND 100);
