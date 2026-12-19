import { Injectable, Logger, OnApplicationBootstrap } from '@nestjs/common';
import * as argon2 from 'argon2';
import { cityDay } from '../common/city-day';
import { AIRPORT_TEST } from '../common/test-airport';
import type { FactKind } from '../facts/facts';
import { goalState } from '../goals/goals';
import { INTERIORS } from '../world/interiors';
import { DatabaseService } from './database.service';

/// TEST_USER_PASSWORD changes it where strangers can connect.
const TEST_PASSWORD = process.env.TEST_USER_PASSWORD || 'prueba123';

/// The first one is staff, the second a regular player to try things on.
export const TEST_USERS = [
  { username: 'Prueba', password: TEST_PASSWORD, character: 'Carlos_Prueba', staffLevel: 3 },
  { username: 'Prueba2', password: TEST_PASSWORD, character: 'Ana_Prueba', staffLevel: 0 },
];

/// In front of the airport, one door to every interior there is.
const DOOR_Y = -2333.5;
const DOOR_Z = 13.55;
export const TEST_DOORS: { name: string; x: number; interior: string; price: number; owner?: string }[] = [
  { name: 'Casa de Ana', x: 1621.0, interior: 'Casa de Sweet', price: 800, owner: TEST_USERS[1].character }, // locked
  { name: 'Casa pequeña', x: 1629.0, interior: 'Casa de Ryder', price: 800 },
  { name: 'Casa de prueba', x: 1636.0, interior: 'Casa de CJ', price: 1500 },
  { name: 'Bar del Aeropuerto', x: 1650.0, interior: 'Bar', price: 0 },
  { name: 'Súper del Aeropuerto', x: 1656.0, interior: 'Tienda 24/7', price: 0 },
  { name: 'Ropa del Aeropuerto', x: 1671.0, interior: 'Tienda de ropa', price: 0 },
  { name: 'Armas del Aeropuerto', x: 1676.0, interior: 'Tienda de armas', price: 0 },
  { name: 'Pizzería del Aeropuerto', x: 1681.0, interior: 'Pizzería', price: 0 },
  { name: 'Hamburguesas del Aeropuerto', x: 1686.0, interior: 'Hamburguesería', price: 0 },
  { name: 'Gimnasio del Aeropuerto', x: 1691.0, interior: 'Gimnasio', price: 0 },
  { name: 'Oficinas del Aeropuerto', x: 1696.0, interior: 'Oficinas', price: 0 },
  { name: 'Comisaría del Aeropuerto', x: 1701.0, interior: 'Comisaría', price: 0 },
];
export const TEST_DOOR_SPOTS = TEST_DOORS.map((d) => ({ name: d.name, x: d.x, y: DOOR_Y, z: DOOR_Z }));

/// SEED_TEST_USER=true (also in production while the beta lasts): keeps two known accounts to try the server.
@Injectable()
export class TestUserSeeder implements OnApplicationBootstrap {
  private readonly logger = new Logger(TestUserSeeder.name);

  constructor(private readonly db: DatabaseService) {}

  async onApplicationBootstrap() {
    if (process.env.RP_ENV === 'production') {
      // Their password is known: without the variable they are shut, even if a copied database brought them along.
      if (process.env.SEED_TEST_USER !== 'true') await this.disableTestUsers();
      // The airport test needs its doors; they give nobody an account.
      if (AIRPORT_TEST) await this.doors();
    }
    if (process.env.SEED_TEST_USER !== 'true') return;
    if (await this.namesTaken()) return;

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

    // Something in the pockets of the first one, to try using, giving and selling.
    await this.db.query(
      `INSERT INTO inventory_items (character_id, item, quantity)
       SELECT c.id, i.item, i.quantity FROM characters c,
         (VALUES ('sandwich', 3), ('medkit', 1), ('rod', 1)) AS i(item, quantity)
       WHERE c.name = $1
       ON CONFLICT DO NOTHING`,
      [TEST_USERS[0].character],
    );

    // A car of their own next to the arrival point, to try keys, trunk and fuel.
    await this.db.query(
      `INSERT INTO vehicles (model_key, owner_character_id, x, y, z, angle, fuel)
       SELECT 'premier', c.id, 1642.0, -2328.0, 13.4, 90, 20 FROM characters c
       WHERE c.name = $1 AND NOT EXISTS (SELECT 1 FROM vehicles WHERE owner_character_id = c.id)`,
      [TEST_USERS[0].character],
    );

    // The second one is always someone new, to try the first steps.
    for (const table of ['guide_progress', 'deliveries', 'job_progress']) {
      await this.db.query(
        `DELETE FROM ${table} WHERE character_id = (SELECT id FROM characters WHERE name = $1)`,
        [TEST_USERS[1].character],
      );
    }

    // Nothing lies on the ground any more: cleans the items that older starts left for ever.
    await this.db.query("DELETE FROM ground_items WHERE dropped_at = 'infinity'");
    await this.doors();

    // Something in the trunk of their car, to take out.
    await this.db.query(
      `INSERT INTO vehicle_trunk (vehicle_id, item, quantity)
       SELECT v.id, i.item, i.quantity FROM vehicles v JOIN characters c ON c.id = v.owner_character_id,
         (VALUES ('soda', 2), ('medkit', 1)) AS i(item, quantity)
       WHERE c.name = $1 AND v.model_key = 'premier'
       ON CONFLICT DO NOTHING`,
      [TEST_USERS[0].character],
    );

    // The airport shop starts nearly empty, so there is a truckload to take to it.
    await this.db.query(
      `INSERT INTO shop_stock (door_id, units) SELECT id, 6 FROM doors WHERE name = $1
       ON CONFLICT (door_id) DO UPDATE SET units = 6, updated_at = NOW()`,
      ['Súper del Aeropuerto'],
    );

    await this.errandInProgress();
    await this.goalProgress();
  }

  /// The doors, always where TEST_DOORS says (older databases had them elsewhere).
  private async doors() {
    for (const door of TEST_DOORS) {
      const inside = INTERIORS[door.interior];
      await this.db.query(
        `INSERT INTO doors (name, out_x, out_y, out_z, out_angle, in_x, in_y, in_z, in_angle, in_interior, price,
                            interior_name, owner_character_id, locked)
         SELECT $1::varchar, $2, $3, $4, 0, $5, $6, $7, $8, $9, $10, $11,
                (SELECT id FROM characters WHERE name = $12::varchar), $12::varchar IS NOT NULL
         WHERE NOT EXISTS (SELECT 1 FROM doors WHERE name = $1::varchar)`,
        [door.name, door.x, DOOR_Y, DOOR_Z, inside.x, inside.y, inside.z, inside.angle, inside.interior, door.price,
          door.interior, door.owner ?? null],
      );
      await this.db.query('UPDATE doors SET out_x = $2, out_y = $3, out_z = $4 WHERE name = $1', [
        door.name, door.x, DOOR_Y, DOOR_Z,
      ]);
    }
  }

  /// The first one comes in with an errand on its second step (the fish are caught,
  /// they are still to be sold) and a streak of two days. Once a day, never over what is done.
  private async errandInProgress() {
    const day = cityDay();
    const [first] = (await this.db.query<{ id: string }>('SELECT id FROM characters WHERE name = $1', [TEST_USERS[0].character])).rows;
    const made = await this.db.query(
      `INSERT INTO errand_days (character_id, day, errands) VALUES ($1, $2, $3) ON CONFLICT DO NOTHING`,
      [first.id, day, ['ivan_ahorro', 'chucho_primero', 'aurelio_mercado']],
    );
    if (made.rowCount !== 1) return;
    await this.db.query(
      `INSERT INTO facts (character_id, kind, amount, night, weather) VALUES ($1, 'fish', 2, false, 'clear')`,
      [first.id],
    );
    await this.db.query(
      `INSERT INTO inventory_items (character_id, item, quantity) VALUES ($1, 'fish', 2)
       ON CONFLICT (character_id, item) DO UPDATE SET quantity = GREATEST(inventory_items.quantity, 2)`,
      [first.id],
    );
    await this.db.query(
      `INSERT INTO errand_streaks (character_id, days, last_day) VALUES ($1, 2, ($2::date - 1))
       ON CONFLICT (character_id) DO UPDATE SET days = 2, last_day = ($2::date - 1)
       WHERE errand_streaks.last_day < $2::date`,
      [first.id, day],
    );
  }

  /// Some of the week's city goal already done by the first one, so the board shows a bar that moves.
  /// Dated before today's errands were handed out: it must not finish one of them without paying it.
  private async goalProgress() {
    const [first] = (await this.db.query<{ id: string }>('SELECT id FROM characters WHERE name = $1', [TEST_USERS[0].character])).rows;
    const state = await goalState(this.db, first.id, cityDay());
    if (state.mine > 0) return;
    const [kind, weight] = Object.entries(state.goal.weights)[0] as [FactKind, number];
    await this.db.query("INSERT INTO facts (character_id, kind, amount, night, weather, created_at) VALUES ($1, $2, $3, false, 'clear', NOW() - INTERVAL '1 minute')", [
      first.id,
      kind,
      Math.max(1, Math.ceil(state.goal.minimum / 2 / weight)),
    ]);
  }

  /// Someone real may have registered with one of these names: their account is never touched.
  private async namesTaken(): Promise<boolean> {
    for (const user of TEST_USERS) {
      const taken = await this.db.query(
        `SELECT 1 FROM accounts a WHERE lower(a.username) = lower($1)
           AND NOT EXISTS (SELECT 1 FROM characters c WHERE c.account_id = a.id AND c.name = $2)
         UNION ALL
         SELECT 1 FROM characters c JOIN accounts a ON a.id = c.account_id
         WHERE lower(c.name) = lower($2) AND a.username <> $1`,
        [user.username, user.character],
      );
      if (!taken.rowCount) continue;
      this.logger.warn(`Test users not created: ${user.username} or ${user.character} belongs to someone else`);
      return true;
    }
    return false;
  }

  private async disableTestUsers() {
    for (const user of TEST_USERS) {
      const res = await this.db.query<{ id: string; password_hash: string }>(
        'SELECT id, password_hash FROM accounts WHERE lower(username) = lower($1)',
        [user.username],
      );
      const account = res.rows[0];
      if (!account || !(await argon2.verify(account.password_hash, user.password))) continue;
      await this.db.query("UPDATE accounts SET ban_until = 'infinity', staff_level = 0 WHERE id = $1", [account.id]);
      this.logger.warn(`Test user disabled in production: ${user.username}`);
    }
  }
}
