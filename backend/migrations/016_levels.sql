-- Experience of the character, apart from the level of each job.
ALTER TABLE characters ADD COLUMN xp INTEGER NOT NULL DEFAULT 0;

-- What they already did counts: the same amounts a fact gives from now on.
UPDATE characters c SET xp = COALESCE((
    SELECT SUM(j.completed * CASE j.job WHEN 'delivery' THEN 10 WHEN 'freight' THEN 20
                                        WHEN 'packing' THEN 2 WHEN 'fishing' THEN 3 ELSE 0 END)
    FROM job_progress j WHERE j.character_id = c.id), 0);
