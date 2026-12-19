-- Pay for playing: seconds of real activity towards the next paycheck, and how
-- many were paid each day.
ALTER TABLE characters ADD COLUMN active_seconds INTEGER NOT NULL DEFAULT 0;

CREATE TABLE paydays (
    character_id UUID NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
    day DATE NOT NULL,
    paid INTEGER NOT NULL DEFAULT 0,
    PRIMARY KEY (character_id, day)
);
