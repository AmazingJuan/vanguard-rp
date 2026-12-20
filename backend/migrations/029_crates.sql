-- A crate holds one kind of weapon, or the magazines of one. Like a weapon, its item key ends in its own number
-- ("crate:gun:m4:CJ-000001"), so it is carried, dropped and given like anything else; what is inside is here.
-- Rows are never deleted: what a lost crate had inside can still be looked up.
CREATE SEQUENCE crate_serial;
CREATE TABLE crates (
    item TEXT PRIMARY KEY,
    magazines INTEGER NOT NULL DEFAULT 0 CHECK (magazines >= 0),
    created_by UUID REFERENCES characters(id) ON DELETE SET NULL,
    created_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

-- A weapon is inside one crate at most. The last one in is the first one out.
CREATE TABLE crate_weapons (
    weapon TEXT PRIMARY KEY REFERENCES weapons(item) ON DELETE CASCADE,
    crate TEXT NOT NULL REFERENCES crates(item) ON DELETE CASCADE,
    position BIGSERIAL
);
CREATE INDEX crate_weapons_crate ON crate_weapons (crate, position);
