-- Experience per job, and the delivery each character has under way.
CREATE TABLE job_progress (
    character_id UUID NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
    job TEXT NOT NULL,
    completed INTEGER NOT NULL DEFAULT 0,
    last_at TIMESTAMPTZ NOT NULL DEFAULT 'epoch',
    PRIMARY KEY (character_id, job)
);

CREATE TABLE deliveries (
    character_id UUID PRIMARY KEY REFERENCES characters(id) ON DELETE CASCADE,
    destination TEXT NOT NULL,
    x REAL NOT NULL,
    y REAL NOT NULL,
    z REAL NOT NULL,
    pay BIGINT NOT NULL,
    started_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
    -- Arriving sooner than this is not possible on a bike.
    not_before TIMESTAMPTZ NOT NULL
);
