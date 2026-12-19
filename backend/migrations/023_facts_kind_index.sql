-- The weekly goal adds up what everyone did of some kinds since Monday.
CREATE INDEX facts_kind_created_idx ON facts (kind, created_at);
