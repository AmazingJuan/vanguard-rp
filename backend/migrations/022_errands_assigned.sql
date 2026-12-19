-- Only what is done after receiving an errand counts for it: asking for the
-- board late in the day must not hand out errands that are already finished.
ALTER TABLE errand_days ADD COLUMN assigned_at TIMESTAMPTZ NOT NULL DEFAULT NOW();
