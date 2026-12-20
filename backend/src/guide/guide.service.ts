import { Injectable } from '@nestjs/common';
import { Caller, CallerService } from '../auth/caller.service';
import { refusal } from '../common/rejected';
import { Status } from '../common/status';
import { DatabaseService } from '../infrastructure/database.service';
import { KINDS, RUN_MINUTES } from '../work/work.rules';
import { Facts, GuideEvent, stepFor } from './guide.rules';

export interface GuideRequest extends Caller {
  event?: GuideEvent;
}

@Injectable()
export class GuideService {
  constructor(
    private readonly db: DatabaseService,
    private readonly callers: CallerService,
  ) {}

  /// Notes what happened and answers with the step they are on now.
  async advance(req: GuideRequest) {
    try {
      const who = await this.callers.require(req);
      const spoke = req.event === GuideEvent.SPOKE;
      const skip = req.event === GuideEvent.SKIP;
      if (spoke || skip) {
        await this.db.query(
          `INSERT INTO guide_progress AS g (character_id, spoken, skipped) VALUES ($1, $2, $3)
           ON CONFLICT (character_id)
           DO UPDATE SET spoken = g.spoken OR EXCLUDED.spoken, skipped = g.skipped OR EXCLUDED.skipped`,
          [who.id, spoke, skip],
        );
      }
      return { status: Status.OK, message: '', step: stepFor(await this.facts(who.id)) };
    } catch (err) {
      return refusal(err);
    }
  }

  private async facts(characterId: string): Promise<Facts> {
    const res = await this.db.query<Facts>(
      `SELECT COALESCE(g.spoken, FALSE) AS spoken, COALESCE(g.skipped, FALSE) AS skipped,
              (SELECT COALESCE(SUM(j.completed), 0)::int FROM job_progress j
               WHERE j.character_id = c.id AND j.job = ANY($3)) AS delivered,
              EXISTS (SELECT 1 FROM work_crew w JOIN work_runs r ON r.id = w.run_id WHERE w.character_id = c.id
                      AND r.last_at + make_interval(mins => $2) >= NOW()) AS carrying
       FROM characters c
       LEFT JOIN guide_progress g ON g.character_id = c.id
       WHERE c.id = $1`,
      [characterId, RUN_MINUTES, [...KINDS, 'delivery']],
    );
    return res.rows[0];
  }
}
