import { Injectable } from '@nestjs/common';
import { PoolClient } from 'pg';
import { Caller, CallerService, Character } from '../auth/caller.service';
import { Rejected, refusal } from '../common/rejected';
import { Status } from '../common/status';
import { charge, lockBalances, reward } from '../economy/ledger';
import { record } from '../facts/facts';
import { DatabaseService } from '../infrastructure/database.service';
import { CLOTHES_SHOP, OUTFIT_PREFIX, OUTFITS, outfitOf } from './clothes';
import { carriedWeapons, draw, loadEmpty, makeWeapon, RoundsLeft, saveRounds } from './armoury';
import { CRATE_COUNT, countOf, crateView, makeCrate, openCrate, putIn, takeOut, touchCrate } from './crates';
import { crateMinutes, crateOf, crateOrder, CRATES } from './crates.rules';
import { BAG_SLOTS, FOOD, groundMinutes, isFish, isMagazine, itemType, shopOf, slotsUsed } from './items';
import { add, handModel, heldBy, known, lockPockets, remove, toggleHand } from './pockets';
import { CREATE_LEVEL, MAGAZINES, WEAPONS } from './weapons.rules';

export interface ItemRequest extends Caller {
  item: string;
  targetCharacterId: string;
  health?: number; // as the game sees them, when using something
  armor?: number;
  at?: { position?: { x: number; y: number; z: number }; angle?: number; interior?: number; virtualWorld?: number };
}

export interface TradeRequest extends Caller {
  doorId: number;
  item: string;
}

@Injectable()
export class InventoryService {
  constructor(
    private readonly db: DatabaseService,
    private readonly callers: CallerService,
  ) {}

  async inventory(req: Caller) {
    try {
      const who = await this.callers.require(req);
      const items = await this.carried(who.id);
      return {
        status: Status.OK,
        items,
        slotsUsed: slotsUsed(items.map((i) => i.key)),
        slots: BAG_SLOTS,
        handModel: items.find((i) => i.held)?.model ?? 0,
      };
    } catch (err) {
      return refusal(err);
    }
  }

  /// The weapons someone carries, after writing down the bullets the game saw them spend.
  async syncWeapons(req: Caller & { left?: RoundsLeft[] }) {
    try {
      const who = await this.callers.require(req);
      const weapons = await this.db.withTransaction(async (client) => {
        await lockPockets(client, [who.id]);
        await saveRounds(client, who.id, req.left ?? []);
        await loadEmpty(client, who.id);
        return carriedWeapons(client, who.id);
      });
      return {
        status: Status.OK,
        weapons: weapons.map(({ item, rounds, loads, type, spare }) => ({
          key: item,
          name: type.name,
          gameId: type.gameId,
          model: type.model,
          long: type.long,
          rounds,
          loads,
          magazine: MAGAZINES[type.magazine].rounds,
          spare,
        })),
      };
    } catch (err) {
      return refusal(err);
    }
  }

  /// What the staff can make out of nothing.
  async creatable(req: Caller) {
    try {
      this.requireStaff(await this.callers.require(req));
      return {
        status: Status.OK,
        items: [
          ...Object.entries(WEAPONS),
          ...Object.entries(MAGAZINES),
          ...Object.entries(CRATES).map(([key, crate]) => [`${key}:full`, crate] as const),
          ...Object.entries(CRATES).map(([key, crate]) => [`${key}:empty`, crate] as const),
        ].map(([key, { name, model }]) => ({ key, name, model })),
      };
    } catch (err) {
      return refusal(err);
    }
  }

  /// It goes to their own bag (a crate, to their arms), and the record keeps who made it.
  create(req: ItemRequest) {
    return this.change(req, [], async (client, me, who) => {
      this.requireStaff(who);
      const order = crateOrder(req.item);
      const made = order && (await makeCrate(client, order.type, order.full, me));
      const key = made ? made.key : isMagazine(req.item) ? req.item : await makeWeapon(client, req.item, me);
      await add(client, me, key);
      await client.query(
        `INSERT INTO audit_logs (event_type, actor_character_id, target_character_id, metadata)
         VALUES ('ADMIN_CREATE_ITEM', $1, $1, $2)`,
        [me, JSON.stringify(made ? { item: key, full: order!.full, weapons: made.weapons } : { item: key })],
      );
      return { itemName: known(key).name };
    });
  }

  private requireStaff(who: Character) {
    if (who.staffLevel < CREATE_LEVEL) throw new Rejected(Status.FORBIDDEN, 'No tienes permiso');
  }

  /// One click: what can be consumed is, a weapon is drawn, and anything else goes to the hand or back to the bag.
  use(req: ItemRequest) {
    return this.change(req, [], async (client, me) => {
      const type = known(req.item);
      if (type.weapon) return { itemName: await draw(client, me, req.item), handModel: 0 };
      if (isMagazine(req.item)) throw new Rejected(Status.VALIDATION_ERROR, 'Se usa solo al disparar');
      if (!type.heal && !type.armor) {
        await toggleHand(client, me, req.item);
        return { itemName: type.name };
      }
      if (type.spared) {
        if (type.heal && (req.health ?? 0) >= 100) throw new Rejected(Status.VALIDATION_ERROR, 'Ya tienes la vida completa');
        if (type.armor && (req.armor ?? 0) >= 100) throw new Rejected(Status.VALIDATION_ERROR, 'Tu chaleco está entero');
      }
      await remove(client, me, req.item);
      return { heal: type.heal ?? 0, armor: type.armor ?? 0, itemName: type.name };
    });
  }

  give(req: ItemRequest) {
    return this.change(req, [req.targetCharacterId], async (client, me) => {
      const target = await this.callers.find(req.targetCharacterId);
      if (!target || target.id === me) throw new Rejected(Status.NOT_FOUND, 'Personaje no encontrado');
      await remove(client, me, req.item);
      await add(client, target.id, req.item, 'A esa persona no le cabe más', 'A esa persona no le cabe más');
      return { itemName: known(req.item).name };
    });
  }

  drop(req: ItemRequest) {
    return this.change(req, [], async (client, me) => {
      const at = req.at?.position;
      if (!at) throw new Rejected(Status.VALIDATION_ERROR, 'Falta el sitio');
      const item = req.item || (await heldBy(client, me)); // unnamed: what is in the hands
      if (!item) throw new Rejected(Status.VALIDATION_ERROR, 'No llevas nada en las manos');
      await remove(client, me, item);
      const minutes = crateOf(item) ? crateMinutes(await countOf(client, item)) : groundMinutes(item);
      await client.query(
        `INSERT INTO ground_items (item, x, y, z, interior, virtual_world, expires_at, angle)
         VALUES ($1, $2, $3, $4, $5, $6, NOW() + make_interval(mins => $7), $8)`,
        [item, at.x, at.y, at.z, req.at?.interior ?? 0, req.at?.virtualWorld ?? 0, minutes, req.at?.angle ?? 0],
      );
      return { groundChanged: true, itemName: known(item).name };
    });
  }

  pickUp(req: Caller & { groundId: number }) {
    return this.change(req, [], async (client, me) => {
      // Deleting it is what claims it: only one of two people gets the row.
      const res = await client.query<{ item: string }>(
        'DELETE FROM ground_items WHERE id = $1 AND expires_at > NOW() RETURNING item',
        [req.groundId],
      );
      if (!res.rows[0]) throw new Rejected(Status.NOT_FOUND, 'Ya no está');
      await add(client, me, res.rows[0].item);
      return { groundChanged: true, itemName: known(res.rows[0].item).name };
    });
  }

  /// Looks inside a crate on the ground.
  crate(req: Caller & { groundId: number }) {
    return this.change(req, [], async (client, me) => {
      const crate = await openCrate(client, req.groundId);
      await touchCrate(client, req.groundId, crate.count);
      return crateView(client, me, crate);
    });
  }

  /// Takes things out of a crate on the ground or puts them in, and shows what is left.
  moveCrate(req: Caller & { groundId: number; into: boolean; quantity: number }) {
    return this.change(req, [], async (client, me) => {
      const crate = await openCrate(client, req.groundId);
      const quantity = Math.max(0, req.quantity ?? 0);
      const { moved, message } = req.into
        ? await putIn(client, me, crate, quantity)
        : await takeOut(client, me, crate, Math.max(1, quantity));
      crate.count += req.into ? moved : -moved;
      await touchCrate(client, req.groundId, crate.count);
      return { ...(await crateView(client, me, crate)), message };
    });
  }

  async ground() {
    await this.db.query('DELETE FROM ground_items WHERE expires_at <= NOW()');
    const res = await this.db.query<{
      id: number; item: string; x: number; y: number; z: number; interior: number; virtual_world: number; angle: number; count: number | null;
    }>(`SELECT g.*, ${CRATE_COUNT} AS count FROM ground_items g LEFT JOIN crates c ON c.item = g.item ORDER BY g.id`);
    return {
      items: res.rows.flatMap((r) => {
        const type = itemType(r.item);
        if (!type) return [];
        const at = { position: { x: r.x, y: r.y, z: r.z }, angle: r.angle, interior: r.interior, virtualWorld: r.virtual_world };
        return [{
          id: r.id, item: r.item, name: type.name, model: type.model, at,
          count: r.count ?? 0, capacity: type.crate?.capacity ?? 0,
        }];
      }),
    };
  }

  async shop(req: Caller & { doorId: number }) {
    try {
      const who = await this.callers.require(req);
      const { shop, interior } = await this.shopBehind(req.doorId);
      if (interior === CLOTHES_SHOP) return { status: Status.OK, message: '', forSale: await this.outfits(who.id), wanted: [] };
      const carried = await this.carried(who.id);
      return {
        status: Status.OK,
        message: '',
        forSale: Object.entries(shop.sells).map(([key, price]) => {
          const { name, model } = known(key);
          return { key, name, model, price };
        }),
        wanted: carried.filter((i) => shop.buys[i.key]).map((i) => ({ ...i, price: shop.buys[i.key] })),
      };
    } catch (err) {
      return refusal(err);
    }
  }

  buy(req: TradeRequest) {
    return this.change(req, [], async (client, me) => {
      const { shop, interior } = await this.shopBehind(req.doorId);
      if (interior === CLOTHES_SHOP) return this.dress(client, me, req.item);
      const price = shop.sells[req.item];
      if (!price) throw new Rejected(Status.NOT_FOUND, 'Aquí no venden eso');
      await add(client, me, req.item);
      await charge(client, me, price, 'shop_purchase');
      const progress = FOOD.includes(req.item) ? await record(client, me, 'food_bought') : undefined;
      return { itemName: known(req.item).name, progress };
    });
  }

  sell(req: TradeRequest) {
    return this.change(req, [], async (client, me) => {
      const price = (await this.shopBehind(req.doorId)).shop.buys[req.item];
      if (!price) throw new Rejected(Status.NOT_FOUND, 'Aquí no compran eso');
      await remove(client, me, req.item);
      await reward(client, me, price, 'shop_sale');
      const progress = isFish(req.item) ? await record(client, me, 'fish_sold') : undefined;
      return { itemName: known(req.item).name, progress };
    });
  }

  /// One transaction with everyone involved locked; a refusal undoes all of it.
  private async change(
    req: Caller,
    others: string[],
    work: (client: PoolClient, characterId: string, who: Character) => Promise<object>,
  ) {
    try {
      const who = await this.callers.require(req);
      const targets = (await Promise.all(others.map((id) => this.callers.find(id)))).flatMap((c) => c?.id ?? []);
      return await this.db.withTransaction(async (client) => {
        await lockPockets(client, [who.id, ...targets]);
        const result = await work(client, who.id, who);
        const { cash } = await lockBalances(client, who.id);
        return { status: Status.OK, message: '', cash, handModel: await handModel(client, who.id), ...result };
      });
    } catch (err) {
      return refusal(err);
    }
  }

  /// Buying an outfit puts it on; one already paid for costs nothing again.
  private async dress(client: PoolClient, characterId: string, key: string) {
    const outfit = outfitOf(key);
    if (!outfit) throw new Rejected(Status.NOT_FOUND, 'Aquí no venden eso');
    const owned = await client.query(
      'INSERT INTO wardrobe (character_id, skin_id) VALUES ($1, $2) ON CONFLICT DO NOTHING',
      [characterId, outfit.skin],
    );
    let progress;
    if (owned.rowCount === 1) {
      await charge(client, characterId, outfit.price, 'clothes');
      progress = await record(client, characterId, 'clothes');
    }
    await client.query('UPDATE characters SET skin_id = $2 WHERE id = $1', [characterId, outfit.skin]);
    const { cash } = await lockBalances(client, characterId);
    return { cash, itemName: outfit.name, skin: outfit.skin, progress };
  }

  /// Price 0 marks what is already in the wardrobe.
  private async outfits(characterId: string) {
    const res = await this.db.query<{ skin_id: number }>('SELECT skin_id FROM wardrobe WHERE character_id = $1', [
      characterId,
    ]);
    const owned = new Set(res.rows.map((r) => r.skin_id));
    return OUTFITS.map((o) => ({
      key: `${OUTFIT_PREFIX}${o.skin}`,
      name: o.name,
      model: o.skin,
      price: owned.has(o.skin) ? 0 : o.price,
    }));
  }

  private async shopBehind(doorId: number) {
    const res = await this.db.query<{ interior_name: string }>('SELECT interior_name FROM doors WHERE id = $1', [
      doorId,
    ]);
    const shop = res.rows[0] && shopOf(res.rows[0].interior_name);
    if (!shop) throw new Rejected(Status.NOT_FOUND, 'Aquí no hay ninguna tienda');
    return { shop, interior: res.rows[0].interior_name };
  }

  private async carried(characterId: string) {
    const res = await this.db.query<{ item: string; quantity: number }>(
      'SELECT item, quantity FROM inventory_items WHERE character_id = $1 ORDER BY item',
      [characterId],
    );
    const held = await heldBy(this.db, characterId);
    return res.rows.flatMap((r) => {
      const type = itemType(r.item);
      if (!type) return [];
      const usable = !!(type.heal || type.armor);
      return [{ key: r.item, name: type.name, model: type.model, quantity: r.quantity, usable, held: r.item === held }];
    });
  }
}
