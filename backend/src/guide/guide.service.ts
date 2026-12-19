import { Injectable } from '@nestjs/common';
import { Caller, CallerService } from '../auth/caller.service';
import { refusal } from '../common/rejected';
import { Status } from '../common/status';
import { DatabaseService } from '../infrastructure/database.service';
import { DELIVERY_MINUTES } from '../jobs/job.rules';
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
              COALESCE(j.completed, 0) AS delivered,
              EXISTS (SELECT 1 FROM deliveries d WHERE d.character_id = c.id
                      AND d.started_at + make_interval(mins => $2) >= NOW()) AS carrying
       FROM characters c
       LEFT JOIN guide_progress g ON g.character_id = c.id
       LEFT JOIN job_progress j ON j.character_id = c.id AND j.job = 'delivery'
       WHERE c.id = $1`,
      [characterId, DELIVERY_MINUTES],
    );
    return res.rows[0];
  }
}
