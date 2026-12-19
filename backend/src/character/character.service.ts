import { Injectable } from '@nestjs/common';
import { DatabaseService } from '../infrastructure/database.service';
import { Status } from '../common/status';
import { credit } from '../payday/payday';
import { activeCredit } from '../payday/payday.rules';
import { HOSPITAL, MAX_CHARACTERS, STARTING_SKIN } from './character.rules';

const RP_NAME_REGEX = /^(?=.{3,24}$)[A-Z][a-z]+_[A-Z][a-z]+$/;

export interface CharacterState {
  characterId: string;
  health: number;
  armor: number;
  dead?: boolean;
  transform?: {
    position?: { x: number; y: number; z: number };
    angle?: number;
    interior?: number;
    virtualWorld?: number;
  };
}

@Injectable()
export class CharacterService {
  constructor(private readonly db: DatabaseService) {}

  async listCharacters(accountId: string) {
    const res = await this.db.query<{
      id: string;
      name: string;
      skin_id: number;
      cash: string;
      bank_balance: string;
    }>(
      `SELECT id, name, skin_id, cash, bank_balance
       FROM characters
       WHERE account_id = $1
       ORDER BY created_at ASC`,
      [accountId],
    );

    return {
      status: Status.OK,
      canCreate: res.rows.length < MAX_CHARACTERS,
      characters: res.rows.map((r) => ({
        id: r.id,
        name: r.name,
        skinId: r.skin_id,
        cash: Number(r.cash),
        bankBalance: Number(r.bank_balance),
      })),
    };
  }

  async createCharacter(accountId: string, name: string) {
    if (!RP_NAME_REGEX.test(name)) {
      return {
        status: Status.VALIDATION_ERROR,
        message: 'El nombre debe tener el formato Nombre_Apellido (máximo 24 letras)',
      };
    }

    try {
      return await this.db.withTransaction(async (client) => {
        // Locking the account stops parallel requests from passing the limit.
        await client.query('SELECT 1 FROM accounts WHERE id = $1 FOR UPDATE', [accountId]);
        const count = await client.query<{ n: string }>(
          'SELECT COUNT(*) AS n FROM characters WHERE account_id = $1',
          [accountId],
        );
        if (Number(count.rows[0].n) >= MAX_CHARACTERS) {
          return {
            status: Status.CHARACTER_LIMIT,
            message: `Máximo ${MAX_CHARACTERS} personajes por cuenta`,
          };
        }

        const inserted = await client.query<{
          id: string;
          name: string;
          skin_id: number;
          cash: string;
          bank_balance: string;
        }>(
          `INSERT INTO characters (account_id, name, skin_id)
           VALUES ($1, $2, $3)
           RETURNING id, name, skin_id, cash, bank_balance`,
          [accountId, name, STARTING_SKIN],
        );
        const row = inserted.rows[0];
        await client.query('INSERT INTO wardrobe (character_id, skin_id) VALUES ($1, $2)', [row.id, STARTING_SKIN]);
        return {
          status: Status.OK,
          message: 'Personaje creado',
          character: {
            id: row.id,
            name: row.name,
            skinId: row.skin_id,
            cash: Number(row.cash),
            bankBalance: Number(row.bank_balance),
          },
        };
      });
    } catch (err) {
      if ((err as { code?: string }).code !== '23505') throw err; // unique_violation
      return { status: Status.ALREADY_EXISTS, message: 'Ese nombre ya existe' };
    }
  }

  async loadCharacter(accountId: string, characterId: string) {
    const res = await this.db.query<{
      id: string;
      account_id: string;
      name: string;
      skin_id: number;
      cash: string;
      bank_balance: string;
      health: number;
      armor: number;
      pos_x: number;
      pos_y: number;
      pos_z: number;
      angle: number;
      interior: number;
      virtual_world: number;
    }>(
      `SELECT id, account_id, name, skin_id, cash, bank_balance,
              health, armor, pos_x, pos_y, pos_z, angle, interior, virtual_world
       FROM characters
       WHERE id = $1 AND account_id = $2`,
      [characterId, accountId],
    );

    if (res.rowCount === 0) {
      return { status: Status.NOT_FOUND, message: 'Character not found' };
    }

    const row = res.rows[0];
    return {
      status: Status.OK,
      message: 'Loaded',
      character: {
        id: row.id,
        accountId: row.account_id,
        name: row.name,
        skinId: row.skin_id,
        cash: Number(row.cash),
        bankBalance: Number(row.bank_balance),
        health: row.health,
        armor: row.armor,
        transform: {
          position: { x: row.pos_x, y: row.pos_y, z: row.pos_z },
          angle: row.angle,
          interior: row.interior,
          virtualWorld: row.virtual_world,
        },
        respawn: HOSPITAL,
      },
    };
  }

  async saveCharacterState(accountId: string, data: CharacterState) {
    // Dead (or at zero health): wake up at the hospital instead of dying again on login.
    const dead = data.dead || data.health <= 0;
    const transform = dead ? HOSPITAL : data.transform;
    const health = dead ? 100 : Math.min(data.health, 100);
    const armor = dead ? 0 : Math.min(Math.max(data.armor, 0), 100);
    const pos = transform?.position;
    return this.db.withTransaction(async (client) => {
      // Locked: the pay for time played is added to what the last save left.
      const before = await client.query<{
        pos_x: number; pos_y: number; pos_z: number; interior: number; elapsed: string; worked: boolean;
      }>(
        `SELECT pos_x, pos_y, pos_z, interior, EXTRACT(EPOCH FROM NOW() - updated_at) AS elapsed,
                EXISTS (SELECT 1 FROM facts f WHERE f.character_id = characters.id AND f.created_at > characters.updated_at) AS worked
         FROM characters WHERE id = $1 AND account_id = $2 FOR NO KEY UPDATE`,
        [data.characterId, accountId],
      );
      if (!before.rows[0]) return { status: Status.NOT_FOUND };
      await client.query(
        `UPDATE characters
         SET health = $1,
             armor = $2,
             pos_x = COALESCE($3, pos_x),
             pos_y = COALESCE($4, pos_y),
             pos_z = COALESCE($5, pos_z),
             angle = COALESCE($6, angle),
             interior = COALESCE($7, interior),
             virtual_world = COALESCE($8, virtual_world),
             updated_at = NOW()
         WHERE id = $9`,
        [
          health,
          armor,
          pos?.x ?? null,
          pos?.y ?? null,
          pos?.z ?? null,
          transform?.angle ?? null,
          transform?.interior ?? null,
          transform?.virtualWorld ?? null,
          data.characterId,
        ],
      );

      if (dead || !pos) return { status: Status.OK };
      const was = before.rows[0];
      const seconds = activeCredit(
        Number(was.elapsed),
        { x: was.pos_x, y: was.pos_y, z: was.pos_z, interior: was.interior },
        { ...pos, interior: transform?.interior ?? was.interior },
        was.worked,
      );
      const pay = await credit(client, data.characterId, seconds);
      return { status: Status.OK, cash: pay.cash ?? 0, progress: { notes: pay.notes } };
    });
  }
}
