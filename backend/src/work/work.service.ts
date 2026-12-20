import { Injectable } from '@nestjs/common';
import { PoolClient } from 'pg';
import { Caller, CallerService } from '../auth/caller.service';
import { Rejected, refusal } from '../common/rejected';
import { Status } from '../common/status';
import { reward } from '../economy/ledger';
import { Progress, record } from '../facts/facts';
import { DatabaseService } from '../infrastructure/database.service';
import { lockPockets } from '../inventory/pockets';
import { DEPOT, Point } from '../jobs/job.rules';
import {
  CREW_PERCENT,
  HOME_REACH,
  JOBS,
  JOIN_REACH,
  KINDS,
  MAX_CREW,
  REACH,
  RUN_MINUTES,
  Stop,
  WorkKind,
  detailOf,
  flat,
  jobOf,
  leastSeconds,
  metresOf,
  payFor,
  routeFor,
  shareOf,
  tookPart,
} from './work.rules';

export interface WorkRequest extends Caller {
  at?: Point;
  kind?: string;
  run?: number;
  stop?: number;
  present?: string[];
}

interface RunRow {
  id: number;
  kind: WorkKind;
  stops: Stop[];
  done: number;
  pay: string;
  early: boolean;
  expired: boolean;
}

const view = (run: RunRow) => {
  const stop = run.stops[run.done];
  const job = JOBS[run.kind];
  return {
    id: run.id,
    kind: run.kind,
    name: job.name,
    stop: run.done,
    stops: run.stops.length,
    destination: stop.name,
    position: { x: stop.x, y: stop.y, z: stop.z },
    pay: Number(run.pay),
    onFoot: job.onFoot && !stop.home,
    holdMs: job.holdMs,
    vehicle: job.vehicle,
    returning: Boolean(stop.home),
  };
};

/// Locks always go characters first (in order) and then the run, so that nobody waits in a circle.
@Injectable()
export class WorkService {
  constructor(
    private readonly db: DatabaseService,
    private readonly callers: CallerService,
  ) {}

  list(req: WorkRequest) {
    return this.locked(req, async (client, me) => {
      this.requireHome(req, HOME_REACH);
      const done = await this.completed(client, me);
      return {
        crewPercent: CREW_PERCENT,
        offers: KINDS.map((kind) => {
          const route = this.routeOf(me, kind, done);
          return { kind, name: JOBS[kind].name, detail: detailOf(kind, route), metres: Math.round(metresOf(route)), pay: payFor(kind, route) };
        }),
      };
    });
  }

  start(req: WorkRequest) {
    return this.locked(req, async (client, me) => {
      this.requireHome(req, HOME_REACH);
      if (!jobOf(req.kind ?? '')) throw new Rejected(Status.NOT_FOUND, 'Ese trabajo no existe');
      const kind = req.kind as WorkKind;
      await this.sweep(client);
      // The game only asks for one without a route: whatever is here was left behind by a crash.
      await this.out(client, me);

      const route = this.routeOf(me, kind, await this.completed(client, me));
      const created = await client.query<{ id: number }>(
        `INSERT INTO work_runs (kind, stops, pay, not_before) VALUES ($1, $2, $3, NOW() + make_interval(secs => $4)) RETURNING id`,
        [kind, JSON.stringify(route), payFor(kind, route), leastSeconds(kind, DEPOT, route[0])],
      );
      await client.query('INSERT INTO work_crew (character_id, run_id) VALUES ($1, $2)', [me, created.rows[0].id]);
      return { run: view((await this.runOf(client, me))!) };
    });
  }

  join(req: WorkRequest) {
    return this.locked(req, async (client, me) => {
      this.requireHome(req, JOIN_REACH);
      await this.sweep(client);
      const id = Number(req.run ?? 0);
      if ((await this.crew(client, id)).some((m) => m.character_id === me)) {
        throw new Rejected(Status.ALREADY_EXISTS, 'Ya estás en ese equipo');
      }
      await this.out(client, me);
      const run = await this.lockRun(client, id);
      if (!run || run.expired) throw new Rejected(Status.NOT_FOUND, 'Ese equipo ya no está');
      if (run.done > 0) throw new Rejected(Status.VALIDATION_ERROR, 'Ese equipo ya salió');
      if ((await this.crew(client, run.id)).length >= MAX_CREW) throw new Rejected(Status.VALIDATION_ERROR, 'El equipo está completo');
      await client.query('INSERT INTO work_crew (character_id, run_id) VALUES ($1, $2)', [me, run.id]);
      return { run: view(run) };
    });
  }

  current(req: WorkRequest) {
    return this.locked(req, async (client, me) => {
      const run = await this.runOf(client, me);
      if (!run) throw new Rejected(Status.NOT_FOUND, 'No tienes ningún trabajo en curso');
      return { run: view(run) };
    });
  }

  leave(req: WorkRequest) {
    return this.locked(req, async (client, me) => {
      await this.out(client, me, Number(req.run ?? 0));
      return {};
    });
  }

  async arrive(req: WorkRequest) {
    try {
      const who = await this.callers.require(req);
      const id = Number(req.run ?? 0);
      return await this.db.withTransaction(async (client) => {
        const expected = await this.crew(client, id);
        if (!expected.some((m) => m.character_id === who.id)) throw new Rejected(Status.NOT_FOUND, 'No tienes ningún trabajo en curso');
        await lockPockets(client, expected.map((m) => m.character_id));
        const run = await this.lockRun(client, id);
        const crew = run ? await this.crew(client, id) : [];
        if (!run || !crew.some((m) => m.character_id === who.id)) throw new Rejected(Status.NOT_FOUND, 'No tienes ningún trabajo en curso');
        if (crew.some((m) => !expected.some((e) => e.character_id === m.character_id))) {
          throw new Rejected(Status.TOO_MANY_ATTEMPTS, 'Espera un momento'); // someone got in meanwhile
        }
        if (run.expired) {
          await client.query('DELETE FROM work_runs WHERE id = $1', [id]);
          return { status: Status.NOT_FOUND, message: 'Tardaste demasiado: el trabajo se canceló' };
        }
        if (Number(req.stop ?? 0) !== run.done) throw new Rejected(Status.ALREADY_EXISTS, 'Esa parada ya está hecha');
        const here = run.stops[run.done];
        if (!req.at || !(flat(req.at, here) <= REACH)) throw new Rejected(Status.VALIDATION_ERROR, 'No es aquí');
        if (run.early) throw new Rejected(Status.VALIDATION_ERROR, 'Llegaste imposiblemente rápido');

        const present = crew.map((m) => m.character_id).filter((c) => c === who.id || (req.present ?? []).includes(c));
        await client.query(
          'UPDATE work_crew SET stops = stops + 1, team_stops = team_stops + $2 WHERE run_id = $1 AND character_id = ANY($3)',
          [id, present.length > 1 ? 1 : 0, present],
        );
        const next = run.stops[run.done + 1];
        if (next) {
          await client.query(
            'UPDATE work_runs SET done = done + 1, last_at = NOW(), not_before = NOW() + make_interval(secs => $2) WHERE id = $1',
            [id, leastSeconds(run.kind, here, next)],
          );
          return { status: Status.OK, message: '', finished: false, run: view({ ...run, done: run.done + 1 }) };
        }
        const payments = await this.payAll(client, run, req.at);
        await client.query('DELETE FROM work_runs WHERE id = $1', [id]);
        return { status: Status.OK, message: '', finished: true, payments };
      });
    } catch (err) {
      return refusal(err);
    }
  }

  private async payAll(client: PoolClient, run: RunRow, at: Point) {
    const total = run.stops.length;
    const payments: { characterId: string; paid: number; cash: number; progress?: Progress }[] = [];
    for (const member of await this.crew(client, run.id)) {
      if (!member.stops) continue;
      let progress: Progress | undefined;
      if (tookPart(member.stops, total)) {
        await client.query(
          `INSERT INTO job_progress (character_id, job, completed, last_at) VALUES ($1, $2, 1, NOW())
           ON CONFLICT (character_id, job) DO UPDATE SET completed = job_progress.completed + 1, last_at = NOW()`,
          [member.character_id, run.kind],
        );
        progress = await record(client, member.character_id, run.kind, { at });
      }
      const paid = shareOf(Number(run.pay), member.stops, member.team_stops, total);
      const { cash } = await reward(client, member.character_id, paid, 'job_route');
      payments.push({ characterId: member.character_id, paid, cash, progress });
    }
    return payments;
  }

  /// One transaction with the character locked: one step at a time per person.
  private async locked(req: WorkRequest, work: (client: PoolClient, characterId: string) => Promise<object>) {
    try {
      const who = await this.callers.require(req);
      return await this.db.withTransaction(async (client) => {
        await lockPockets(client, [who.id]);
        return { status: Status.OK, message: '', ...(await work(client, who.id)) };
      });
    } catch (err) {
      return refusal(err);
    }
  }

  /// Out of the crew; the last one takes the route with them. With `only`, just if it is that route:
  /// an answer that comes late must not undo a newer one.
  private async out(client: PoolClient, me: string, only = 0) {
    const left = await client.query<{ run_id: number }>(
      'DELETE FROM work_crew WHERE character_id = $1 AND ($2 = 0 OR run_id = $2) RETURNING run_id',
      [me, only],
    );
    if (!left.rows[0]) return;
    const run = await this.lockRun(client, left.rows[0].run_id);
    if (run && !(await this.crew(client, run.id)).length) await client.query('DELETE FROM work_runs WHERE id = $1', [run.id]);
  }

  private requireHome(req: WorkRequest, reach: number) {
    if (!req.at || !(flat(req.at, DEPOT) <= reach)) throw new Rejected(Status.VALIDATION_ERROR, 'Tienes que estar en la central de trabajo');
  }

  /// How many routes of each kind they have finished.
  private async completed(client: PoolClient, me: string): Promise<Map<string, number>> {
    const res = await client.query<{ job: string; completed: number }>(
      'SELECT job, completed FROM job_progress WHERE character_id = $1 AND job = ANY($2)',
      [me, KINDS],
    );
    return new Map(res.rows.map((r) => [r.job, r.completed]));
  }

  /// It changes only by finishing it: giving up and asking again does not bring a better one.
  private routeOf(me: string, kind: WorkKind, done: Map<string, number>) {
    return routeFor(kind, `${me}:${kind}:${done.get(kind) ?? 0}`, done.size === 0);
  }

  private async runOf(client: PoolClient, me: string): Promise<RunRow | undefined> {
    const res = await client.query<RunRow>(`${RUN} JOIN work_crew c ON c.run_id = r.id WHERE c.character_id = $1`, [me]);
    return res.rows[0]?.expired ? undefined : res.rows[0];
  }

  private async lockRun(client: PoolClient, id: number): Promise<RunRow | undefined> {
    return (await client.query<RunRow>(`${RUN} WHERE r.id = $1 FOR UPDATE OF r`, [id])).rows[0];
  }

  private async crew(client: PoolClient, id: number) {
    const res = await client.query<{ character_id: string; stops: number; team_stops: number }>(
      'SELECT character_id, stops, team_stops FROM work_crew WHERE run_id = $1 ORDER BY character_id',
      [id],
    );
    return res.rows;
  }

  /// Forgotten routes, so that nobody is stuck in one. Those in use right now are left alone.
  private async sweep(client: PoolClient) {
    await client.query(
      `DELETE FROM work_runs WHERE id IN (
         SELECT id FROM work_runs WHERE last_at < NOW() - make_interval(mins => ${RUN_MINUTES}) FOR UPDATE SKIP LOCKED)`,
    );
  }
}

const RUN = `SELECT r.id, r.kind, r.stops, r.done, r.pay, NOW() < r.not_before AS early,
                    r.last_at < NOW() - make_interval(mins => ${RUN_MINUTES}) AS expired
             FROM work_runs r`;
