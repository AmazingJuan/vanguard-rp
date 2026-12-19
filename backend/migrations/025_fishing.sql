-- What is on the hook (decided when it bites, told when it is landed), each person's best
-- of every species and the city's record. Existing fish in pockets keep working: the old
-- items are still sold at the same price.
CREATE TABLE fish_hooks (
    character_id UUID PRIMARY KEY REFERENCES characters(id) ON DELETE CASCADE,
    species TEXT NOT NULL,
    grams INTEGER NOT NULL CHECK (grams > 0),
    hooked_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
    fatigue_ms INTEGER NOT NULL,
    limit_ms INTEGER NOT NULL
);

CREATE TABLE fish_bests (
    character_id UUID NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
    species TEXT NOT NULL,
    grams INTEGER NOT NULL,
    caught_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
    PRIMARY KEY (character_id, species)
);

CREATE TABLE fish_records (
    species TEXT PRIMARY KEY,
    grams INTEGER NOT NULL,
    character_id UUID REFERENCES characters(id) ON DELETE SET NULL,
    holder TEXT NOT NULL,
    caught_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);
