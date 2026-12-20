-- What a character has in the hand: one of the things they carry. When the last one leaves
-- the bag (given, dropped, sold, stored) the hand empties by itself.
CREATE TABLE held_items (
    character_id UUID PRIMARY KEY REFERENCES characters(id) ON DELETE CASCADE,
    item TEXT NOT NULL,
    FOREIGN KEY (character_id, item) REFERENCES inventory_items(character_id, item) ON DELETE CASCADE
);
