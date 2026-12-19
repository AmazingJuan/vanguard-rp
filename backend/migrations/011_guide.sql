-- The first steps of a new character. No row means they have not started.
CREATE TABLE guide_progress (
    character_id UUID PRIMARY KEY REFERENCES characters(id) ON DELETE CASCADE,
    spoken BOOLEAN NOT NULL DEFAULT FALSE,
    skipped BOOLEAN NOT NULL DEFAULT FALSE
);

-- Whoever was already here is not new.
INSERT INTO guide_progress (character_id, spoken, skipped)
SELECT id, TRUE, TRUE FROM characters;
