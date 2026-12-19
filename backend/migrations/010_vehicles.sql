CREATE TABLE vehicles (
    id SERIAL PRIMARY KEY,
    model_key TEXT NOT NULL,
    colour INTEGER NOT NULL DEFAULT 1,
    owner_character_id UUID NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
    x REAL NOT NULL,
    y REAL NOT NULL,
    z REAL NOT NULL,
    angle REAL NOT NULL,
    health REAL NOT NULL DEFAULT 1000,
    panels INTEGER NOT NULL DEFAULT 0,
    doors INTEGER NOT NULL DEFAULT 0,
    lights INTEGER NOT NULL DEFAULT 0,
    tyres INTEGER NOT NULL DEFAULT 0,
    fuel REAL NOT NULL,
    locked BOOLEAN NOT NULL DEFAULT TRUE,
    impounded BOOLEAN NOT NULL DEFAULT FALSE,
    created_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

CREATE INDEX idx_vehicles_owner ON vehicles(owner_character_id);

CREATE TABLE vehicle_keys (
    vehicle_id INTEGER NOT NULL REFERENCES vehicles(id) ON DELETE CASCADE,
    character_id UUID NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
    PRIMARY KEY (vehicle_id, character_id)
);

CREATE TABLE vehicle_trunk (
    vehicle_id INTEGER NOT NULL REFERENCES vehicles(id) ON DELETE CASCADE,
    item TEXT NOT NULL,
    quantity INTEGER NOT NULL CHECK (quantity > 0),
    PRIMARY KEY (vehicle_id, item)
);
