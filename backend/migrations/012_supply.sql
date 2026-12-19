-- The food chain: crates packed at the warehouse travel to the shops that sell them.
CREATE TABLE warehouse (
    id INTEGER PRIMARY KEY CHECK (id = 1),
    stock INTEGER NOT NULL DEFAULT 0 CHECK (stock >= 0)
);
INSERT INTO warehouse (id) VALUES (1);

-- No row means the shop still has what it opened with.
CREATE TABLE shop_stock (
    door_id INTEGER PRIMARY KEY REFERENCES doors(id) ON DELETE CASCADE,
    units INTEGER NOT NULL CHECK (units >= 0),
    -- Since when it has been refilling itself, while it is running low.
    updated_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

CREATE TABLE freights (
    character_id UUID PRIMARY KEY REFERENCES characters(id) ON DELETE CASCADE,
    door_id INTEGER NOT NULL REFERENCES doors(id) ON DELETE CASCADE,
    units INTEGER NOT NULL CHECK (units > 0),
    -- Crates packed by players among them; they go back if the trip is dropped.
    packed INTEGER NOT NULL CHECK (packed >= 0),
    pay BIGINT NOT NULL,
    started_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
    not_before TIMESTAMPTZ NOT NULL
);
