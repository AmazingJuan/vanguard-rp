import { Injectable } from '@nestjs/common';
import { PoolClient } from 'pg';
import { Caller, CallerService, Character } from '../auth/caller.service';
import { Rejected, refusal } from '../common/rejected';
import { Status } from '../common/status';
import { charge, reward } from '../economy/ledger';
import { DatabaseService } from '../infrastructure/database.service';
import { shopOf } from '../inventory/items';
import {
  DOOR_NAME,
  DOOR_STAFF_LEVEL,
  DOOR_WORLD_OFFSET,
  DoorAction,
  MAX_DOOR_PRICE,
  MAX_DOORS_PER_CHARACTER,
  doorDenial,
  doorOptions,
  refundFor,
} from './door.rules';
import { INTERIORS } from './interiors';

export interface DoorRequest extends Caller {
  doorId: number;
}

export interface UseDoorRequest extends DoorRequest {
  action: DoorAction | string;
  targetCharacterId: string;
  amount: number | string;
}

export interface CreateDoorRequest extends Caller {
  name: string;
  interior: string;
  outside?: { position?: { x: number; y: number; z: number }; angle?: number; interior?: number; virtualWorld?: number };
}

interface DoorRow {
  id: number;
  name: string;
  out_x: number;
  out_y: number;
  out_z: number;
  out_angle: number;
  in_x: number;
  in_y: number;
  in_z: number;
  in_angle: number;
  in_interior: number;
  price: string;
  owner_character_id: string | null;
  locked: boolean;
  interior_name: string;
}

const state = (row: DoorRow) => ({ price: Number(row.price), ownerId: row.owner_character_id, locked: row.locked });

/// The gRPC loader may deliver enums as numbers or as their proto names.
const actionOf = (value: DoorAction | string): DoorAction =>
  typeof value === 'number' ? value : DoorAction[value.replace('DOOR_ACTION_', '') as keyof typeof DoorAction];

@Injectable()
export class DoorService {
  constructor(
    private readonly db: DatabaseService,
    private readonly callers: CallerService,
  ) {}

  async list() {
    const res = await this.db.query<DoorRow>('SELECT * FROM doors ORDER BY id');
    return {
      interiors: Object.keys(INTERIORS),
      doors: res.rows.map((d) => ({
        id: d.id,
        name: d.name,
        outside: { position: { x: d.out_x, y: d.out_y, z: d.out_z }, angle: d.out_angle, interior: 0, virtualWorld: 0 },
        inside: {
          position: { x: d.in_x, y: d.in_y, z: d.in_z },
          angle: d.in_angle,
          interior: d.in_interior,
          virtualWorld: DOOR_WORLD_OFFSET + d.id,
        },
        price: d.owner_character_id ? 0 : Number(d.price),
        owned: d.owner_character_id !== null,
        shop: shopOf(d.interior_name) !== undefined,
      })),
    };
  }

  async describe(req: DoorRequest) {
    try {
      const who = await this.callers.require(req);
      return await this.db.withTransaction(async (client) => {
        const door = await this.door(client, req.doorId);
        const options = doorOptions(state(door), await this.visitor(client, door.id, who));
        const price = Number(door.price);
        return {
          status: Status.OK,
          message: '',
          title: door.name,
          options: options.map((action) => ({
            action,
            amount: action === DoorAction.BUY ? price : action === DoorAction.SELL ? refundFor(price) : 0,
          })),
        };
      });
    } catch (err) {
      return refusal(err);
    }
  }

  async create(req: CreateDoorRequest) {
    try {
      const who = await this.callers.require(req);
      if (who.staffLevel < DOOR_STAFF_LEVEL) throw new Rejected(Status.FORBIDDEN, 'No tienes permiso');
      const name = req.name.trim();
      if (!DOOR_NAME.test(name)) {
        throw new Rejected(Status.VALIDATION_ERROR, 'El nombre debe tener entre 3 y 32 letras o números');
      }
      if (!Object.hasOwn(INTERIORS, req.interior)) throw new Rejected(Status.NOT_FOUND, 'Ese interior no existe');
      const at = req.outside?.position;
      if (!at || req.outside?.interior || req.outside?.virtualWorld) {
        throw new Rejected(Status.VALIDATION_ERROR, 'Las puertas se crean desde la calle');
      }
      const inside = INTERIORS[req.interior];
      await this.db.withTransaction(async (client) => {
        const inserted = await client.query<{ id: number }>(
          `INSERT INTO doors (name, out_x, out_y, out_z, out_angle, in_x, in_y, in_z, in_angle, in_interior, interior_name)
           VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11) RETURNING id`,
          [name, at.x, at.y, at.z, req.outside?.angle ?? 0, inside.x, inside.y, inside.z, inside.angle, inside.interior, req.interior],
        );
        await this.audit(client, 'DOOR_CREATE', who.id, { doorId: inserted.rows[0].id, name });
      });
      return { status: Status.OK, message: `Puerta creada: ${name}`, changed: true };
    } catch (err) {
      return refusal(err);
    }
  }

  async use(req: UseDoorRequest) {
    try {
      const who = await this.callers.require(req);
      const action = actionOf(req.action);
      return await this.db.withTransaction(async (client) => {
        // Character before door, everywhere: two people never wait on each other.
        await client.query('SELECT 1 FROM characters WHERE id = $1 FOR NO KEY UPDATE', [who.id]);
        const door = await this.door(client, req.doorId);
        const visitor = await this.visitor(client, door.id, who);
        const denial = doorDenial(action, state(door), visitor);
        // Buying twice (a repeated request) is the same purchase, not a second one.
        if (action === DoorAction.BUY && door.owner_character_id === who.id) {
          return { status: Status.OK, message: 'Ya es tuya', changed: false, cash: await this.cash(client, who.id) };
        }
        if (denial) throw new Rejected(Status.FORBIDDEN, denial);
        const result = await this.apply(client, action, door, who, req);
        return { status: Status.OK, cash: await this.cash(client, who.id), ...result };
      });
    } catch (err) {
      return refusal(err);
    }
  }

  private async apply(client: PoolClient, action: DoorAction, door: DoorRow, who: Character, req: UseDoorRequest) {
    const price = Number(door.price);
    switch (action) {
      case DoorAction.ENTER:
        return { message: '', changed: false };
      case DoorAction.LOCK:
      case DoorAction.UNLOCK: {
        const locked = action === DoorAction.LOCK;
        await client.query('UPDATE doors SET locked = $2 WHERE id = $1', [door.id, locked]);
        return { message: locked ? 'Cierras con llave' : 'Abres la cerradura', changed: false };
      }
      case DoorAction.BUY: {
        if (Number(req.amount) !== price) {
          throw new Rejected(Status.VALIDATION_ERROR, `El precio cambió: ahora son $${price}`);
        }
        const owned = await client.query('SELECT COUNT(*) AS n FROM doors WHERE owner_character_id = $1', [who.id]);
        if (Number(owned.rows[0].n) >= MAX_DOORS_PER_CHARACTER) {
          throw new Rejected(Status.FORBIDDEN, `No puedes tener más de ${MAX_DOORS_PER_CHARACTER} propiedades`);
        }
        await charge(client, who.id, price, 'property_purchase');
        await client.query('UPDATE doors SET owner_character_id = $2, locked = TRUE WHERE id = $1', [door.id, who.id]);
        return { message: `Compraste ${door.name} por $${price}`, changed: true };
      }
      case DoorAction.SELL: {
        const refund = refundFor(price);
        if (refund > 0) await reward(client, who.id, refund, 'property_sale');
        await this.vacate(client, door.id);
        return { message: `Vendiste ${door.name} por $${refund}`, changed: true };
      }
      case DoorAction.GIVE_KEY: {
        const target = await this.callers.find(req.targetCharacterId);
        if (!target || target.id === who.id) throw new Rejected(Status.NOT_FOUND, 'Personaje no encontrado');
        await client.query('INSERT INTO door_keys (door_id, character_id) VALUES ($1, $2) ON CONFLICT DO NOTHING', [
          door.id,
          target.id,
        ]);
        return { message: 'Le diste una copia de la llave', changed: false };
      }
      case DoorAction.CHANGE_LOCKS:
        await client.query('DELETE FROM door_keys WHERE door_id = $1', [door.id]);
        return { message: 'Cambiaste la cerradura: las copias ya no sirven', changed: false };
      case DoorAction.SET_PRICE: {
        const next = Number(req.amount);
        if (!Number.isInteger(next) || next < 0 || next > MAX_DOOR_PRICE) {
          throw new Rejected(Status.VALIDATION_ERROR, `El precio va de 0 a ${MAX_DOOR_PRICE}`);
        }
        // An owned door keeps its price: it is what the refund is based on.
        if (door.owner_character_id) throw new Rejected(Status.FORBIDDEN, 'Ya tiene dueño');
        await client.query('UPDATE doors SET price = $2 WHERE id = $1', [door.id, next]);
        await this.audit(client, 'DOOR_PRICE', who.id, { doorId: door.id, price: next });
        return { message: next ? `En venta por $${next}` : 'Ya no está en venta', changed: true };
      }
      case DoorAction.DELETE: {
        // Deleting someone's property gives them back what they paid.
        if (door.owner_character_id && price > 0) {
          await reward(client, door.owner_character_id, price, 'property_removed');
        }
        // Whoever logged out inside wakes up on the street.
        await client.query(
          `UPDATE characters SET pos_x = $2, pos_y = $3, pos_z = $4, interior = 0, virtual_world = 0
           WHERE virtual_world = $1`,
          [DOOR_WORLD_OFFSET + door.id, door.out_x, door.out_y, door.out_z],
        );
        await client.query('DELETE FROM doors WHERE id = $1', [door.id]);
        await this.audit(client, 'DOOR_DELETE', who.id, { doorId: door.id, name: door.name });
        return { message: `Puerta borrada: ${door.name}`, changed: true };
      }
    }
  }

  private async vacate(client: PoolClient, doorId: number) {
    await client.query('UPDATE doors SET owner_character_id = NULL, locked = FALSE WHERE id = $1', [doorId]);
    await client.query('DELETE FROM door_keys WHERE door_id = $1', [doorId]);
  }

  private async door(client: PoolClient, id: number) {
    const res = await client.query<DoorRow>('SELECT * FROM doors WHERE id = $1 FOR UPDATE', [id]);
    if (!res.rows[0]) throw new Rejected(Status.NOT_FOUND, 'Esa puerta ya no existe');
    return res.rows[0];
  }

  private async visitor(client: PoolClient, doorId: number, who: Character) {
    const key = await client.query('SELECT 1 FROM door_keys WHERE door_id = $1 AND character_id = $2', [
      doorId,
      who.id,
    ]);
    return { characterId: who.id, staffLevel: who.staffLevel, hasKey: key.rows.length > 0 };
  }

  private async cash(client: PoolClient, characterId: string) {
    const res = await client.query<{ cash: string }>('SELECT cash FROM characters WHERE id = $1', [characterId]);
    return Number(res.rows[0].cash);
  }

  private audit(client: PoolClient, event: string, actorId: string, metadata: object) {
    return client.query('INSERT INTO audit_logs (event_type, actor_character_id, metadata) VALUES ($1, $2, $3)', [
      event,
      actorId,
      JSON.stringify(metadata),
    ]);
  }
}
