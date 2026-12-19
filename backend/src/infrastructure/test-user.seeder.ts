import { Injectable, Logger, OnApplicationBootstrap } from '@nestjs/common';
import * as argon2 from 'argon2';
import { DatabaseService } from './database.service';

/// The first one is staff, the second a regular player to try things on.
export const TEST_USERS = [
  { username: 'Prueba', password: 'prueba123', character: 'Carlos_Prueba', staffLevel: 3 },
  { username: 'Prueba2', password: 'prueba123', character: 'Ana_Prueba', staffLevel: 0 },
];

/// Development only (SEED_TEST_USER=true): keeps a known account to try the server.
@Injectable()
export class TestUserSeeder implements OnApplicationBootstrap {
  private readonly logger = new Logger(TestUserSeeder.name);

  constructor(private readonly db: DatabaseService) {}

  async onApplicationBootstrap() {
    if (process.env.SEED_TEST_USER !== 'true') return;

    for (const user of TEST_USERS) {
      const hash = await argon2.hash(user.password, { type: argon2.argon2id });
      await this.db.query(
        `INSERT INTO accounts (username, password_hash, staff_level) VALUES ($1, $2, $3)
         ON CONFLICT (username) DO UPDATE
         SET password_hash = EXCLUDED.password_hash, staff_level = EXCLUDED.staff_level,
             ban_until = NULL`,
        [user.username, hash, user.staffLevel],
      );
      await this.db.query(
        `INSERT INTO characters (account_id, name)
         SELECT id, $2 FROM accounts WHERE username = $1
         ON CONFLICT (name) DO NOTHING`,
        [user.username, user.character],
      );
      this.logger.warn(`Test user ready: ${user.username}`);
    }
  }
}
