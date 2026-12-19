-- Errands of the neighbours replace the daily missions of before. What a person
-- has each day is stored the first time it is asked, so that a level gained
-- halfway does not change it; progress is counted from facts.
CREATE TABLE errand_days (
    character_id UUID NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
    day DATE NOT NULL,
    errands TEXT[] NOT NULL,
    PRIMARY KEY (character_id, day)
);

-- Paid errands: the primary key is what stops two simultaneous calls paying twice.
CREATE TABLE errand_claims (
    character_id UUID NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
    day DATE NOT NULL,
    errand TEXT NOT NULL,
    paid BIGINT NOT NULL CHECK (paid > 0),
    claimed_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
    PRIMARY KEY (character_id, day, errand)
);

-- Days in a row with at least one errand.
CREATE TABLE errand_streaks (
    character_id UUID PRIMARY KEY REFERENCES characters(id) ON DELETE CASCADE,
    days INTEGER NOT NULL CHECK (days >= 0),
    last_day DATE NOT NULL
);

-- Whoever finished a mission today (the old system, before this migration) has
-- already done their daily task: it counts for the streak and nothing is paid again.
INSERT INTO errand_streaks (character_id, days, last_day)
SELECT DISTINCT character_id, 1, day FROM mission_claims
WHERE day = (NOW() AT TIME ZONE 'America/Bogota')::date
ON CONFLICT DO NOTHING;
