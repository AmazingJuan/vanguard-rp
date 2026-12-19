import { Injectable } from '@nestjs/common';
import { Caller, CallerService } from '../auth/caller.service';
import { cityDay } from '../common/city-day';
import { NoteKind, Progress, nothing } from '../common/progress';
import { Rejected, refusal } from '../common/rejected';
import { Status } from '../common/status';
import { lockBalances, reward } from '../economy/ledger';
import { ErrandStatus, errandStatus, streakOf } from '../errands/errands';
import { payWithStreak, percentDone, placeOf, streakAfter, streakPercent, streakShown } from '../errands/errands.rules';
import { levelFor, levelProgress, titleFor, xpToNext } from '../facts/level.rules';
import { claimRow, claimable, goalState } from '../goals/goals';
import { GOAL_PAY } from '../goals/goals.rules';
import { DatabaseService } from '../infrastructure/database.service';
import { Point, distance } from '../jobs/job.rules';
import { NEIGHBOURS, TALK_REACH, greetings, neighbourOf } from '../neighbours/neighbours.rules';
import { neediestShop } from '../supply/stock';
import { WAREHOUSE_CAPACITY } from '../supply/supply.rules';
import { Weather, clockText, skyAt } from '../world/clock.rules';
import { stepHint } from '../errands/hints';
import { proposalsFor } from './board.rules';

export interface TalkRequest extends Caller {
  neighbour?: string;
  at?: Point;
}

const WEATHER_NAME: Record<Weather, string> = { clear: 'Despejado', cloudy: 'Nublado', rain: 'Lluvia', fog: 'Niebla' };
const SOON_SECONDS = 15 * 60;

/// A line for the board about what the sky allows, only about things that exist.
function hintFor(weather: Weather, night: boolean): string {
  if (weather === 'rain') return 'Llueve: pican más peces';
  if (weather === 'fog') return 'Hay niebla: ve con cuidado en la calle';
  if (night) return 'Es de noche: hay encargos que solo valen ahora';
  return '';
}

@Injectable()
export class BoardService {
  constructor(
    private readonly db: DatabaseService,
    private readonly callers: CallerService,
  ) {}

  async get(req: Caller & { at?: Point }) {
    try {
      const who = await this.callers.require(req);
      const character = await this.db.query<{ xp: number }>('SELECT xp FROM characters WHERE id = $1', [who.id]);
      const xp = character.rows[0].xp;
      const level = levelFor(xp);
      const day = cityDay();
      const sky = skyAt();
      const today = await errandStatus(this.db, who.id, day);
      const streak = await streakOf(this.db, who.id);
      const shown = streakShown(streak.days, streak.lastDay, day);
      const next = streakAfter(streak.days, streak.lastDay, day);
      const warehouse = await this.db.query<{ stock: number }>('SELECT stock FROM warehouse WHERE id = 1');
      const shop = await neediestShop(this.db);
      const open = new Set(today.filter((e) => e.paid === null && !e.advance.done).map((e) => e.errand.steps[e.advance.step].kind));
      const goal = await goalState(this.db, who.id, day);
      return {
        status: Status.OK,
        message: '',
        level,
        xpToNext: xpToNext(xp) ?? 0,
        xpPercent: levelProgress(xp),
        title: titleFor(level) ?? '',
        streakDays: shown,
        streakPercent: streakPercent(shown),
        clock: clockText(sky.time),
        weather: WEATHER_NAME[sky.weather],
        weatherNext: sky.secondsToChange <= SOON_SECONDS && sky.next !== sky.weather ? WEATHER_NAME[sky.next] : '',
        weatherHint: hintFor(sky.weather, sky.night),
        errands: today.map((e) => this.card(e, next)),
        goal: {
          title: goal.goal.title,
          city: goal.city,
          target: goal.target,
          mine: goal.mine,
          minimum: goal.goal.minimum,
          canClaim: claimable(goal),
          claimed: goal.claimed,
          pay: GOAL_PAY,
          daysLeft: goal.daysLeft,
        },
        proposals: proposalsFor({
          shop: shop && { name: shop.name, position: shop.position, units: shop.units },
          roomForCrates: warehouse.rows[0].stock < WAREHOUSE_CAPACITY,
          open,
          raining: sky.weather === 'rain',
          at: req.at,
        }),
      };
    } catch (err) {
      return refusal(err);
    }
  }

  /// Public, as the scenery is: who is where is the same for everyone.
  private card({ errand, advance, paid }: ErrandStatus, next: number) {
    const place = placeOf(errand, advance);
    const neighbour = NEIGHBOURS.find((n) => n.id === errand.neighbour)!;
    return {
      id: errand.id,
      neighbour: neighbour.name,
      skin: neighbour.skin,
      title: errand.title,
      step: paid === null && !advance.done ? errand.steps[advance.step].label : '',
      stepIndex: advance.step,
      steps: errand.steps.length,
      percent: percentDone(errand, advance),
      pay: paid ?? payWithStreak(errand.pay, next),
      paid: paid !== null,
      place: place?.name ?? '',
      position: place?.position,
      hint: paid === null ? stepHint(errand, advance) : '',
    };
  }

  async neighbours() {
    try {
      return {
        status: Status.OK,
        message: '',
        reach: TALK_REACH,
        neighbours: NEIGHBOURS.map((n) => ({
          id: n.id,
          name: n.name,
          skin: n.skin,
          position: n.position,
          angle: n.angle,
          animLibrary: n.pose.library,
          animName: n.pose.name,
          place: n.place,
        })),
      };
    } catch (err) {
      return refusal(err);
    }
  }

  /// What a neighbour says: how the day is, what they ask and how it goes.
  async talk(req: TalkRequest) {
    try {
      const who = await this.callers.require(req);
      const neighbour = neighbourOf(req.neighbour ?? '');
      if (!neighbour) throw new Rejected(Status.NOT_FOUND, 'No conoces a esa persona');
      if (!req.at || distance(req.at, neighbour.position) > TALK_REACH + 2) {
        throw new Rejected(Status.VALIDATION_ERROR, `${neighbour.name} está más lejos`);
      }
      const day = cityDay();
      const sky = skyAt();
      const today = await errandStatus(this.db, who.id, day);
      const helped = await this.db.query<{ n: string }>(
        'SELECT COUNT(*) AS n FROM errand_claims WHERE character_id = $1 AND errand LIKE $2',
        [who.id, `${neighbour.id}\\_%`],
      );
      const lines = greetings(neighbour.id, {
        hour: sky.time.hour,
        night: sky.night,
        weather: sky.weather,
        helped: Number(helped.rows[0].n),
        seed: `${who.id}:${neighbour.id}:${day}:${Math.floor(Date.now() / 600_000)}`,
      });
      const mine = today.find((e) => e.errand.neighbour === neighbour.id);
      const errandLines: string[] = [];
      let mark: { name: string; position: Point } | undefined;
      if (!mine) {
        errandLines.push('Hoy no tengo nada para ti, pero pasa cuando quieras.');
      } else if (mine.paid !== null || mine.advance.done) { // done has no next step to speak of
        errandLines.push(mine.errand.thanks);
      } else {
        const started = mine.advance.step > 0 || mine.advance.got > 0;
        const step = mine.errand.steps[mine.advance.step];
        errandLines.push(started ? `${mine.errand.title}: ${step.label.toLowerCase()}.` : mine.errand.asks);
        const hint = stepHint(mine.errand, mine.advance);
        if (hint) errandLines.push(`${hint}.`);
        const place = placeOf(mine.errand, mine.advance);
        if (place) mark = { name: place.name, position: place.position };
      }
      const streak = await streakOf(this.db, who.id);
      return {
        status: Status.OK,
        message: '',
        name: neighbour.name,
        skin: neighbour.skin,
        place: neighbour.place,
        lines,
        errandLines,
        markName: mark?.name ?? '',
        mark: mark?.position,
        errand: mine && this.card(mine, streakAfter(streak.days, streak.lastDay, day)),
      };
    } catch (err) {
      return refusal(err);
    }
  }

  async claimGoal(req: Caller) {
    try {
      const who = await this.callers.require(req);
      return await this.db.withTransaction(async (client) => {
        await client.query('SELECT 1 FROM characters WHERE id = $1 FOR UPDATE', [who.id]);
        const state = await goalState(client, who.id, cityDay());
        if (state.claimed) throw new Rejected(Status.ALREADY_EXISTS, 'Ya cobraste esta semana');
        if (state.city < state.target) throw new Rejected(Status.VALIDATION_ERROR, 'La meta todavía no se cumple');
        if (!claimable(state)) {
          throw new Rejected(Status.VALIDATION_ERROR, `Faltó tu parte: había que aportar ${state.goal.minimum}`);
        }
        if (!(await claimRow(client, who.id, state.week, GOAL_PAY))) {
          throw new Rejected(Status.ALREADY_EXISTS, 'Ya cobraste esta semana');
        }
        await reward(client, who.id, GOAL_PAY, 'goal');
        const progress: Progress = nothing();
        progress.notes.push({
          kind: NoteKind.MONEY,
          title: 'Meta de la semana',
          text: `${state.goal.title}  +$${GOAL_PAY}`,
          money: GOAL_PAY,
        });
        const { cash } = await lockBalances(client, who.id);
        return { status: Status.OK, message: '', cash, progress };
      });
    } catch (err) {
      return refusal(err);
    }
  }
}
