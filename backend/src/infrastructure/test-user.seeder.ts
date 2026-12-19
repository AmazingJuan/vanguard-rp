import { Injectable, Logger, OnApplicationBootstrap } from '@nestjs/common';
import * as argon2 from 'argon2';
import { DatabaseService } from './database.service';

export const TEST_USER = {
  username: 'Prueba',
  password: 'prueba123',
  character: 'Carlos_Prueba',
};

/// Development only (SEED_TEST_USER=true): keeps a known account to try the server.
@Injectable()
export class TestUserSeeder implements OnApplicationBootstrap {
  private readonly logger = new Logger(TestUserSeeder.name);

  constructor(private readonly db: DatabaseService) {}

  async onApplicationBootstrap() {
    if (process.env.SEED_TEST_USER !== 'true') return;

    const hash = await argon2.hash(TEST_USER.password, { type: argon2.argon2id });
    await this.db.query(
      `INSERT INTO accounts (username, password_hash) VALUES ($1, $2)
       ON CONFLICT (username) DO UPDATE SET password_hash = EXCLUDED.password_hash`,
      [TEST_USER.username, hash],
    );
    await this.db.query(
      `INSERT INTO characters (account_id, name)
       SELECT id, $2 FROM accounts WHERE username = $1
       ON CONFLICT (name) DO NOTHING`,
      [TEST_USER.username, TEST_USER.character],
    );
    this.logger.warn(`Test user ready: ${TEST_USER.username}`);
  }
}
