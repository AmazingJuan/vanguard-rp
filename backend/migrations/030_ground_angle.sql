-- Crates and weapons lie still on the ground, turned the way whoever left them was facing.
ALTER TABLE ground_items ADD COLUMN angle REAL NOT NULL DEFAULT 0;
