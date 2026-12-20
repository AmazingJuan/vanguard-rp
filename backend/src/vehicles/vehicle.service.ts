import { Injectable } from '@nestjs/common';
import { PoolClient } from 'pg';
import { Caller, CallerService, Character } from '../auth/caller.service';
import { Rejected, refusal } from '../common/rejected';
import { Status } from '../common/status';
import { charge, lockBalances, reward } from '../economy/ledger';
import { DatabaseService } from '../infrastructure/database.service';
import { fitsPocket, itemType } from '../inventory/items';
import { record } from '../facts/facts';
import { add, handModel, known, lockPockets, remove } from '../inventory/pockets';
import {
  FUEL_PRICE,
  MAX_VEHICLES_PER_CHARACTER,
  MIN_HEALTH,
  Model,
  PLACES,
  PlaceKind,
  Point,
  TOW_FEE,
  TRUNK_CAPACITY,
  VEHICLE_REACH,
  VehicleAction,
  distance,
  fuelAfter,
  isAt,
  modelOf,
  MODELS,
  refundFor,
  repairCost,
  vehicleDenial,
  conditionOf,
  vehicleMenu,
} from './vehicle.rules';

export interface VehicleState {
  position?: Point;
  angle: number;
  health: number;
  panels: number;
  doors: number;
  lights: number;
  tyres: number;
}

export interface VehicleRequest extends Caller {
  vehicleId: number;
  state?: VehicleState | null;
  at?: Point;
}

export interface UseVehicleRequest {
  vehicle: VehicleRequest;
  action: VehicleAction | string;
  targetCharacterId: string;
  amount: number | string;
}

export interface BuyVehicleRequest extends Caller {
  key: string;
  at?: Point;
}

export interface MoveTrunkRequest {
  vehicle: VehicleRequest;
  item: string;
  intoTrunk: boolean;
}

export interface VehicleReport {
  vehicleId: number;
  state?: VehicleState;
  metres: number;
  engineSeconds: number;
  destroyed: boolean;
}

interface VehicleRow {
  id: number;
  model_key: string;
  colour: number;
  owner_character_id: string;
  x: number;
  y: number;
  z: number;
  angle: number;
  health: number;
  panels: number;
  doors: number;
  lights: number;
  tyres: number;
  fuel: number;
  locked: boolean;
  impounded: boolean;
  keys: string[];
}

const SELECT = `SELECT v.*, ARRAY(SELECT character_id::text FROM vehicle_keys k WHERE k.vehicle_id = v.id) AS keys
                FROM vehicles v`;

/// The gRPC loader may deliver enums as numbers or as their proto names.
const actionOf = (value: VehicleAction | string): VehicleAction =>
  typeof value === 'number'
    ? value
    : VehicleAction[value.replace('VEHICLE_ACTION_', '') as keyof typeof VehicleAction];

/// New vehicles and towed ones are left in a row next to the place.
const parkingSpot = (kind: PlaceKind, id: number) => {
  const { x, y, z } = PLACES.find((p) => p.kind === kind)!.position;
  return { x: x + ((id % 6) - 3) * 4, y: y + 5, z };
};

const view = (row: VehicleRow) => {
  const model = modelOf(row.model_key)!;
  return {
    id: row.id,
    model: model.model,
    name: model.name,
    colour: row.colour,
    state: {
      position: { x: row.x, y: row.y, z: row.z },
      angle: row.angle,
      health: row.health,
      panels: row.panels,
      doors: row.doors,
      lights: row.lights,
      tyres: row.tyres,
    },
    fuel: row.fuel,
    tank: model.tank,
    locked: row.locked,
    impounded: row.impounded,
    ownerId: row.owner_character_id,
    keyHolders: [row.owner_character_id, ...row.keys],
  };
};

@Injectable()
export class VehicleService {
  constructor(
    private readonly db: DatabaseService,
    private readonly callers: CallerService,
  ) {}

  async list() {
    const res = await this.db.query<VehicleRow>(`${SELECT} ORDER BY v.id`);
    return {
      vehicles: res.rows.filter((r) => modelOf(r.model_key)).map(view),
      catalogue: Object.entries(MODELS).map(([key, { name, model, price }]) => ({ key, name, model, price })),
      places: PLACES,
      towFee: TOW_FEE,
    };
  }

  async report(req: { reports?: VehicleReport[] }) {
    const vehicles: ReturnType<typeof view>[] = [];
    for (const report of req.reports ?? []) {
      await this.db.withTransaction(async (client) => {
        const row = await this.find(client, report.vehicleId);
        if (!row || row.impounded) return;
        const fuel = fuelAfter(row.fuel, modelOf(row.model_key)!, report.metres, report.engineSeconds);
        await this.save(client, row, report.state);
        await client.query('UPDATE vehicles SET fuel = $2, impounded = $3 WHERE id = $1', [
          row.id,
          fuel,
          report.destroyed,
        ]);
        vehicles.push(view((await this.find(client, row.id))!));
      });
    }
    return { vehicles };
  }

  describe(req: VehicleRequest) {
    return this.transaction(req, async (client, who) => {
      const row = await this.at(client, req);
      const model = modelOf(row.model_key)!;
      const situation = this.situation(row, who, req.at);
      const known = situation.owner || situation.hasKey;
      const options = vehicleMenu(situation).map(({ action, denied }) => ({
        action,
        // A price tells how much fuel or damage it has: a stranger only gets the ones they can pay.
        amount: known || denied === null ? this.priceOf(action, row, model) : 0,
        denied: denied ?? '',
      }));
      const base = { name: model.name, model: model.model, locked: row.locked, options };
      // A stranger learns the model and that it is shut: no owner, keys, fuel or trunk.
      if (!known) {
        return { ...base, title: model.name, owned: false, hasKey: false };
      }
      const stored = await client.query<{ n: string }>(
        'SELECT COALESCE(SUM(quantity), 0) AS n FROM vehicle_trunk WHERE vehicle_id = $1',
        [row.id],
      );
      const names = situation.owner && row.keys.length
        ? await client.query<{ name: string }>('SELECT name FROM characters WHERE id::text = ANY($1) ORDER BY name', [row.keys])
        : { rows: [] as { name: string }[] };
      return {
        ...base,
        title: `${model.name} - ${Math.floor(row.fuel)}/${model.tank} L`,
        owned: situation.owner,
        hasKey: true,
        fuel: row.fuel,
        tank: model.tank,
        condition: conditionOf(row.health),
        trunkUsed: Number(stored.rows[0].n),
        trunkCapacity: TRUNK_CAPACITY,
        keyNames: names.rows.map((r) => r.name),
      };
    });
  }

  use(req: UseVehicleRequest) {
    const action = actionOf(req.action);
    return this.transaction(req.vehicle, async (client, who) => {
      const row = await this.at(client, req.vehicle);
      const denial = vehicleDenial(action, this.situation(row, who, req.vehicle.at));
      if (denial) throw new Rejected(Status.FORBIDDEN, denial);
      const model = modelOf(row.model_key)!;
      const price = this.priceOf(action, row, model);
      const paying = action === VehicleAction.REFUEL || action === VehicleAction.REPAIR;
      if (paying && Number(req.amount) !== price) {
        throw new Rejected(Status.VALIDATION_ERROR, `El precio cambió: ahora son $${price}`);
      }
      const message = await this.apply(client, action, row, who, req.targetCharacterId, price);
      if (action === VehicleAction.SELL) return { message, removedId: row.id };
      const progress = !paying ? undefined : await record(client, who.id, action === VehicleAction.REFUEL ? 'refuel' : 'repair');
      return { message, vehicle: view((await this.find(client, row.id))!), progress };
    });
  }

  buy(req: BuyVehicleRequest) {
    return this.transaction(req, async (client, who) => {
      const model = modelOf(req.key);
      if (!model) throw new Rejected(Status.NOT_FOUND, 'Ese modelo no se vende');
      if (!isAt(PlaceKind.DEALER, req.at)) throw new Rejected(Status.VALIDATION_ERROR, 'Ve al concesionario');
      const owned = await client.query<{ model_key: string }>(
        'SELECT model_key FROM vehicles WHERE owner_character_id = $1',
        [who.id],
      );
      // One of each model: a repeated request cannot charge twice.
      if (owned.rows.some((r) => r.model_key === req.key)) {
        throw new Rejected(Status.ALREADY_EXISTS, `Ya tienes un ${model.name}`);
      }
      if (owned.rows.length >= MAX_VEHICLES_PER_CHARACTER) {
        throw new Rejected(Status.FORBIDDEN, `No puedes tener más de ${MAX_VEHICLES_PER_CHARACTER} vehículos`);
      }
      await charge(client, who.id, model.price, 'vehicle_purchase');
      const inserted = await client.query<{ id: number }>(
        `INSERT INTO vehicles (model_key, owner_character_id, x, y, z, angle, fuel)
         VALUES ($1, $2, 0, 0, 0, 0, $3) RETURNING id`,
        [req.key, who.id, model.tank],
      );
      const { id } = inserted.rows[0];
      await this.park(client, id, parkingSpot(PlaceKind.DEALER, id));
      return { message: `Compraste un ${model.name} por $${model.price}`, vehicle: view((await this.find(client, id))!) };
    });
  }

  trunk(req: VehicleRequest) {
    return this.transaction(req, async (client, who) => {
      const row = await this.openTrunk(client, req, who);
      const list = async (table: string, column: string, id: number | string) => {
        const res = await client.query<{ item: string; quantity: number }>(
          `SELECT item, quantity FROM ${table} WHERE ${column} = $1 ORDER BY item`,
          [id],
        );
        return res.rows.flatMap((r) => {
          const type = itemType(r.item);
          return type ? [{ key: r.item, name: type.name, model: type.model, quantity: r.quantity }] : [];
        });
      };
      return {
        stored: await list('vehicle_trunk', 'vehicle_id', row.id),
        carried: await list('inventory_items', 'character_id', who.id),
        capacity: TRUNK_CAPACITY,
        handModel: await handModel(client, who.id),
      };
    });
  }

  moveTrunk(req: MoveTrunkRequest) {
    return this.transaction(req.vehicle, async (client, who) => {
      // The vehicle row is locked: two people cannot take the same thing.
      const row = await this.openTrunk(client, req.vehicle, who);
      const type = known(req.item);
      const { name, max } = type;
      if (req.intoTrunk) {
        if (!fitsPocket(type)) throw new Rejected(Status.VALIDATION_ERROR, 'Eso no cabe en el maletero');
        const held = await client.query<{ total: string }>(
          'SELECT COALESCE(SUM(quantity), 0) AS total FROM vehicle_trunk WHERE vehicle_id = $1',
          [row.id],
        );
        if (Number(held.rows[0].total) >= TRUNK_CAPACITY) {
          throw new Rejected(Status.VALIDATION_ERROR, 'El maletero está lleno');
        }
        await remove(client, who.id, req.item);
        await client.query(
          `INSERT INTO vehicle_trunk (vehicle_id, item, quantity) VALUES ($1, $2, 1)
           ON CONFLICT (vehicle_id, item) DO UPDATE SET quantity = vehicle_trunk.quantity + 1`,
          [row.id, req.item],
        );
        return { message: `Guardaste: ${name}` };
      }
      const taken = await client.query<{ quantity: number }>(
        'SELECT quantity FROM vehicle_trunk WHERE vehicle_id = $1 AND item = $2',
        [row.id, req.item],
      );
      if (!taken.rows[0]) throw new Rejected(Status.NOT_FOUND, 'Ya no está');
      await add(client, who.id, req.item, max === 1 ? 'Ya llevas uno' : 'No te cabe más');
      await client.query(
        taken.rows[0].quantity > 1
          ? 'UPDATE vehicle_trunk SET quantity = quantity - 1 WHERE vehicle_id = $1 AND item = $2'
          : 'DELETE FROM vehicle_trunk WHERE vehicle_id = $1 AND item = $2',
        [row.id, req.item],
      );
      return { message: `Sacaste: ${name}` };
    });
  }

  /// One transaction with the person locked first, then the vehicle.
  private async transaction(req: Caller, work: (client: PoolClient, who: Character) => Promise<object>) {
    try {
      const who = await this.callers.require(req);
      return await this.db.withTransaction(async (client) => {
        await lockPockets(client, [who.id]);
        const result = await work(client, who);
        const { cash } = await lockBalances(client, who.id);
        return { status: Status.OK, message: '', cash, ...result };
      });
    } catch (err) {
      return refusal(err);
    }
  }

  /// The vehicle of a request, locked and with what the game sees of it saved.
  private async at(client: PoolClient, req: VehicleRequest) {
    const row = await this.find(client, req.vehicleId);
    if (!row || !modelOf(row.model_key)) throw new Rejected(Status.NOT_FOUND, 'Ese vehículo ya no existe');
    if (row.impounded || !req.state) return row;
    await this.save(client, row, req.state);
    return (await this.find(client, row.id))!;
  }

  private async find(client: PoolClient, id: number): Promise<VehicleRow | undefined> {
    const res = await client.query<VehicleRow>(`${SELECT} WHERE v.id = $1 FOR UPDATE OF v`, [id]);
    return res.rows[0];
  }

  private async save(client: PoolClient, row: VehicleRow, state?: VehicleState) {
    const at = state?.position;
    if (!state || !at) return;
    await client.query(
      `UPDATE vehicles SET x = $2, y = $3, z = $4, angle = $5, health = $6,
         panels = $7, doors = $8, lights = $9, tyres = $10 WHERE id = $1`,
      [
        row.id,
        at.x,
        at.y,
        at.z,
        state.angle,
        Math.min(1000, Math.max(MIN_HEALTH, state.health)),
        state.panels,
        state.doors,
        state.lights,
        state.tyres,
      ],
    );
  }

  private park(client: PoolClient, id: number, spot: Point) {
    return client.query('UPDATE vehicles SET x = $2, y = $3, z = $4, angle = 0 WHERE id = $1', [
      id,
      spot.x,
      spot.y,
      spot.z,
    ]);
  }

  private situation(row: VehicleRow, who: Character, at?: Point) {
    const model = modelOf(row.model_key)!;
    return {
      owner: row.owner_character_id === who.id,
      hasKey: row.keys.includes(who.id),
      locked: row.locked,
      impounded: row.impounded,
      near: !!at && distance(at, row) <= VEHICLE_REACH,
      place: (kind: PlaceKind) => ({ person: isAt(kind, at), vehicle: isAt(kind, row) }),
      missingFuel: model.tank - row.fuel,
      damaged: repairCost(row) > 0,
    };
  }

  private priceOf(action: VehicleAction, row: VehicleRow, model: Model): number {
    switch (action) {
      case VehicleAction.REFUEL:
        return Math.ceil(model.tank - row.fuel) * FUEL_PRICE;
      case VehicleAction.REPAIR:
        return repairCost(row);
      case VehicleAction.SELL:
        return refundFor(model.price);
      case VehicleAction.TOW:
        return TOW_FEE;
      default:
        return 0;
    }
  }

  private async apply(
    client: PoolClient,
    action: VehicleAction,
    row: VehicleRow,
    who: Character,
    targetId: string,
    price: number,
  ): Promise<string> {
    const model = modelOf(row.model_key)!;
    switch (action) {
      case VehicleAction.LOCK:
      case VehicleAction.UNLOCK: {
        const locked = action === VehicleAction.LOCK;
        await client.query('UPDATE vehicles SET locked = $2 WHERE id = $1', [row.id, locked]);
        return locked ? 'Cierras con llave' : 'Abres la cerradura';
      }
      case VehicleAction.REFUEL:
        await charge(client, who.id, price, 'fuel');
        await client.query('UPDATE vehicles SET fuel = $2 WHERE id = $1', [row.id, model.tank]);
        return `Depósito lleno: $${price}`;
      case VehicleAction.REPAIR:
        await charge(client, who.id, price, 'vehicle_repair');
        await this.fix(client, row.id);
        return `Reparado: $${price}`;
      case VehicleAction.GIVE_KEY: {
        const target = await this.callers.find(targetId);
        if (!target || target.id === who.id) throw new Rejected(Status.NOT_FOUND, 'Personaje no encontrado');
        await client.query('INSERT INTO vehicle_keys VALUES ($1, $2) ON CONFLICT DO NOTHING', [row.id, target.id]);
        return 'Le diste una copia de la llave';
      }
      case VehicleAction.CHANGE_LOCKS:
        await client.query('DELETE FROM vehicle_keys WHERE vehicle_id = $1', [row.id]);
        return 'Cambiaste la cerradura: las copias ya no sirven';
      case VehicleAction.SELL: {
        const trunk = await client.query('SELECT 1 FROM vehicle_trunk WHERE vehicle_id = $1 LIMIT 1', [row.id]);
        if (trunk.rows.length) throw new Rejected(Status.VALIDATION_ERROR, 'Vacía el maletero primero');
        await client.query('DELETE FROM vehicles WHERE id = $1', [row.id]);
        await reward(client, who.id, price, 'vehicle_sale');
        return `Vendiste el ${model.name} por $${price}`;
      }
      case VehicleAction.TOW:
        await charge(client, who.id, price, 'tow');
        // A wreck comes back repaired: the fee is the price of destroying it.
        if (row.impounded) await this.fix(client, row.id);
        await this.park(client, row.id, parkingSpot(PlaceKind.DEPOT, row.id));
        await client.query('UPDATE vehicles SET impounded = FALSE, locked = TRUE WHERE id = $1', [row.id]);
        return `Tu ${model.name} te espera fuera: $${price}`;
      default:
        return '';
    }
  }

  private fix(client: PoolClient, id: number) {
    return client.query(
      'UPDATE vehicles SET health = 1000, panels = 0, doors = 0, lights = 0, tyres = 0 WHERE id = $1',
      [id],
    );
  }

  private async openTrunk(client: PoolClient, req: VehicleRequest, who: Character) {
    const row = await this.at(client, req);
    const denial = vehicleDenial(VehicleAction.TRUNK, this.situation(row, who, req.at));
    if (denial) throw new Rejected(Status.FORBIDDEN, denial);
    return row;
  }
}
