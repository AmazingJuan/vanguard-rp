import { Injectable } from '@nestjs/common';
import { Caller, CallerService } from '../auth/caller.service';
import { refusal } from '../common/rejected';
import { Status } from '../common/status';
import { levelFor, xpToNext } from '../facts/level.rules';
import { DatabaseService } from '../infrastructure/database.service';
import { cityDay } from '../common/city-day';
import { errandStatus, streakOf } from '../errands/errands';
import { payWithStreak, percentDone, streakAfter } from '../errands/errands.rules';
import { neediestShop } from '../supply/stock';
import { WAREHOUSE_CAPACITY } from '../supply/supply.rules';
import { proposalsFor } from './board.rules';

@Injectable()
export class BoardService {
  constructor(
    private readonly db: DatabaseService,
    private readonly callers: CallerService,
  ) {}

  async get(req: Caller) {
    try {
      const who = await this.callers.require(req);
      const character = await this.db.query<{ xp: number }>('SELECT xp FROM characters WHERE id = $1', [who.id]);
      const xp = character.rows[0].xp;
      const day = cityDay();
      const today = await errandStatus(this.db, who.id, day);
      const streak = await streakOf(this.db, who.id);
      const warehouse = await this.db.query<{ stock: number }>('SELECT stock FROM warehouse WHERE id = 1');
      const shop = await neediestShop(this.db);
      const open = new Set(today.filter((e) => e.paid === null).map((e) => e.errand.steps[e.advance.step].kind));
      return {
        status: Status.OK,
        message: '',
        level: levelFor(xp),
        xpToNext: xpToNext(xp) ?? 0,
        // Until the board has its own cards for errands: title, percent and pay.
        missions: today.map(({ errand, advance, paid }) => ({
          name: errand.title,
          done: percentDone(errand, advance),
          target: 100,
          reward: paid ?? payWithStreak(errand.pay, streakAfter(streak.days, streak.lastDay, day)),
          paid: paid !== null,
        })),
        bonus: 0,
        bonusPaid: false,
        proposals: proposalsFor({
          shop: shop && { name: shop.name, position: shop.position },
          roomForCrates: warehouse.rows[0].stock < WAREHOUSE_CAPACITY,
          open,
        }),
      };
    } catch (err) {
      return refusal(err);
    }
  }
}
