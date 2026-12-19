-- The goal of each week, fixed the first time anyone asks for it (target included),
-- and who was paid for it: the primary keys are what make both happen once.
CREATE TABLE city_goals (
    week DATE PRIMARY KEY,
    kind TEXT NOT NULL,
    target INTEGER NOT NULL CHECK (target > 0),
    created_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

CREATE TABLE goal_claims (
    character_id UUID NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
    week DATE NOT NULL REFERENCES city_goals(week),
    paid BIGINT NOT NULL CHECK (paid > 0),
    claimed_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
    PRIMARY KEY (character_id, week)
);
