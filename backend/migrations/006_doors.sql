-- Entrances to interiors, created by staff from inside the game.
-- A door's virtual world is 1000 + id, so two doors to the same interior never mix.
CREATE TABLE doors (
    id SERIAL PRIMARY KEY,
    name VARCHAR(32) NOT NULL,
    out_x REAL NOT NULL,
    out_y REAL NOT NULL,
    out_z REAL NOT NULL,
    out_angle REAL NOT NULL,
    in_x REAL NOT NULL,
    in_y REAL NOT NULL,
    in_z REAL NOT NULL,
    in_angle REAL NOT NULL,
    in_interior INTEGER NOT NULL,
    price BIGINT NOT NULL DEFAULT 0 CHECK (price >= 0),
    owner_character_id UUID REFERENCES characters(id) ON DELETE SET NULL,
    locked BOOLEAN NOT NULL DEFAULT FALSE,
    created_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

CREATE TABLE door_keys (
    door_id INTEGER NOT NULL REFERENCES doors(id) ON DELETE CASCADE,
    character_id UUID NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
    PRIMARY KEY (door_id, character_id)
);
