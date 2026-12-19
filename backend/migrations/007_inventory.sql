CREATE TABLE inventory_items (
    character_id UUID NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
    item TEXT NOT NULL,
    quantity INTEGER NOT NULL CHECK (quantity > 0),
    PRIMARY KEY (character_id, item)
);

CREATE TABLE ground_items (
    id SERIAL PRIMARY KEY,
    item TEXT NOT NULL,
    x REAL NOT NULL,
    y REAL NOT NULL,
    z REAL NOT NULL,
    interior INTEGER NOT NULL,
    virtual_world INTEGER NOT NULL,
    dropped_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

-- What a door leads to decides whether it is a shop.
ALTER TABLE doors ADD COLUMN interior_name TEXT NOT NULL DEFAULT '';
UPDATE doors SET interior_name = CASE in_interior
    WHEN 17 THEN 'Tienda 24/7' WHEN 11 THEN 'Bar' WHEN 15 THEN 'Tienda de ropa'
    WHEN 10 THEN 'Hamburguesería' ELSE '' END;
