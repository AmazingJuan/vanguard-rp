-- Daily missions already paid. Which missions a character has each day is
-- worked out, and progress is counted from facts; only the pay is stored, so
-- that nothing is paid twice (the primary key is the lock).
CREATE TABLE mission_claims (
    character_id UUID NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
    day DATE NOT NULL,
    -- A mission id, or 'all' for the bonus of finishing the three.
    mission TEXT NOT NULL,
    paid BIGINT NOT NULL CHECK (paid > 0),
    claimed_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
    PRIMARY KEY (character_id, day, mission)
);
