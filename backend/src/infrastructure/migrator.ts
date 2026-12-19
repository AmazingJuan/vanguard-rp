import { Logger } from '@nestjs/common';
import { readdir, readFile } from 'fs/promises';
import { join } from 'path';
import { PoolClient } from 'pg';

const MIGRATIONS_DIR = join(__dirname, '..', '..', 'migrations');
// Arbitrary constant: stops two backends from migrating at the same time.
const LOCK_ID = 727001;

/// Applies, in name order, the .sql files that have not run yet.
export async function migrate(client: PoolClient): Promise<void> {
  const logger = new Logger('Migrator');
  await client.query('SELECT pg_advisory_lock($1)', [LOCK_ID]);
  try {
    await client.query(
      'CREATE TABLE IF NOT EXISTS schema_migrations (name TEXT PRIMARY KEY, applied_at TIMESTAMPTZ NOT NULL DEFAULT NOW())',
    );
    const done = await client.query<{ name: string }>('SELECT name FROM schema_migrations');
    const applied = new Set(done.rows.map((r) => r.name));
    const files = (await readdir(MIGRATIONS_DIR)).filter((f) => f.endsWith('.sql')).sort();

    for (const name of files.filter((f) => !applied.has(f))) {
      const sql = await readFile(join(MIGRATIONS_DIR, name), 'utf8');
      try {
        await client.query('BEGIN');
        await client.query(sql);
        await client.query('INSERT INTO schema_migrations (name) VALUES ($1)', [name]);
        await client.query('COMMIT');
      } catch (err) {
        await client.query('ROLLBACK');
        throw err;
      }
      logger.log(`Applied ${name}`);
    }
  } finally {
    await client.query('SELECT pg_advisory_unlock($1)', [LOCK_ID]);
  }
}
