-- When it happened, in the city's own time: errands and fishing ask whether it
-- was night or raining. Facts from before this have neither.
ALTER TABLE facts ADD COLUMN night BOOLEAN;
ALTER TABLE facts ADD COLUMN weather TEXT;
