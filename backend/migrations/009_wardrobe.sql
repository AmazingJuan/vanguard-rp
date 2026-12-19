-- Outfits a character has paid for: putting one on again is free.
CREATE TABLE wardrobe (
    character_id UUID NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
    skin_id INTEGER NOT NULL,
    PRIMARY KEY (character_id, skin_id)
);

-- What they already wear is theirs.
INSERT INTO wardrobe (character_id, skin_id) SELECT id, skin_id FROM characters;
