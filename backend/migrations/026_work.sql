-- Jobs along a route, done alone or in a crew. They replace the deliveries and the food chain:
-- the tables of those stay, unused, for when the chain comes back.
CREATE TABLE work_runs (
    id SERIAL PRIMARY KEY,
    kind TEXT NOT NULL,
    -- Every stop in order: [{ "name", "x", "y", "z" }].
    stops JSONB NOT NULL,
    done INTEGER NOT NULL DEFAULT 0 CHECK (done >= 0),
    -- For one person who was at every stop.
    pay BIGINT NOT NULL CHECK (pay > 0),
    -- Finishing the current stop sooner than this is not possible.
    not_before TIMESTAMPTZ NOT NULL,
    last_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

-- One route at a time per person.
CREATE TABLE work_crew (
    character_id UUID PRIMARY KEY REFERENCES characters(id) ON DELETE CASCADE,
    run_id INTEGER NOT NULL REFERENCES work_runs(id) ON DELETE CASCADE,
    -- Stops they were at, and how many of those with company.
    stops INTEGER NOT NULL DEFAULT 0,
    team_stops INTEGER NOT NULL DEFAULT 0
);
CREATE INDEX work_crew_run ON work_crew (run_id);

-- Whoever was halfway through an old job is free to start a new one.
DELETE FROM deliveries;
DELETE FROM freights;

-- The goal of this week may have been about crates or parcels, which nobody can do any more.
UPDATE city_goals SET
    target = CASE WHEN kind IN ('pantry', 'parcels') THEN LEAST(target, 12) ELSE target END,
    kind = CASE kind WHEN 'pantry' THEN 'streets' WHEN 'parcels' THEN 'wheels' ELSE kind END;
