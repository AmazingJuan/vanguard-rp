import { Injectable } from '@nestjs/common';
import { DatabaseService } from '../infrastructure/database.service';

const STATUS_OK = 1;
const STATUS_ALREADY_EXISTS = 3;
const STATUS_NOT_FOUND = 5;
const STATUS_VALIDATION_ERROR = 6;

const RP_NAME_REGEX = /^[A-Z][a-z]+_[A-Z][a-z]+$/;

export interface CharacterState {
  characterId: string;
  health: number;
  armor: number;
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
      status: STATUS_OK,
      characters: res.rows.map((r) => ({
        id: r.id,
        name: r.name,
        skinId: r.skin_id,
        cash: Number(r.cash),
        bankBalance: Number(r.bank_balance),
      })),
    };
  }

  async createCharacter(accountId: string, name: string, skinId: number) {
    if (!RP_NAME_REGEX.test(name)) {
      return {
        status: STATUS_VALIDATION_ERROR,
        message: 'Name must follow Nombre_Apellido format',
      };
    }

    const exists = await this.db.query(
      'SELECT id FROM characters WHERE name = $1',
      [name],
    );
    if (exists.rowCount && exists.rowCount > 0) {
      return {
        status: STATUS_ALREADY_EXISTS,
        message: 'Character name already exists',
      };
    }

    const inserted = await this.db.query<{
      id: string;
      name: string;
      skin_id: number;
      cash: string;
      bank_balance: string;
    }>(
      `INSERT INTO characters (account_id, name, skin_id)
       VALUES ($1, $2, $3)
       RETURNING id, name, skin_id, cash, bank_balance`,
      [accountId, name, skinId],
    );

    const row = inserted.rows[0];
    return {
      status: STATUS_OK,
      message: 'Character created',
      character: {
        id: row.id,
        name: row.name,
        skinId: row.skin_id,
        cash: Number(row.cash),
        bankBalance: Number(row.bank_balance),
      },
    };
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
      return { status: STATUS_NOT_FOUND, message: 'Character not found' };
    }

    const row = res.rows[0];
    return {
      status: STATUS_OK,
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
      },
    };
  }

  async saveCharacterState(accountId: string, data: CharacterState) {
    const pos = data.transform?.position;
    const res = await this.db.query(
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
       WHERE id = $9 AND account_id = $10`,
      [
        data.health,
        data.armor,
        pos?.x ?? null,
        pos?.y ?? null,
        pos?.z ?? null,
        data.transform?.angle ?? null,
        data.transform?.interior ?? null,
        data.transform?.virtualWorld ?? null,
        data.characterId,
        accountId,
      ],
    );

    return { status: res.rowCount ? STATUS_OK : STATUS_NOT_FOUND };
  }
}
