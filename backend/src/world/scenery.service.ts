import { Injectable, Logger } from '@nestjs/common';
import { readdir, readFile } from 'fs/promises';
import { join } from 'path';
import { Caller, CallerService } from '../auth/caller.service';
import { Rejected, refusal } from '../common/rejected';
import { AIRPORT_TEST } from '../common/test-airport';
import { Status } from '../common/status';
import { DatabaseService } from '../infrastructure/database.service';
import { SCENERY_STAFF_LEVEL, emptyScenery, readMap } from './scenery.rules';

const MAX_WARNINGS_SENT = 20;
/// The signs of the airport test: only there while it is on.
const TEST_MAP = 'pruebas-aeropuerto.map';

@Injectable()
export class SceneryService {
  private readonly logger = new Logger(SceneryService.name);
  private readonly directory = process.env.MAPS_DIR ?? join(__dirname, '..', '..', '..', 'maps');

  constructor(
    private readonly db: DatabaseService,
    private readonly callers: CallerService,
  ) {}

  async load() {
    return (await this.read()).scenery;
  }

  async reload(req: Caller) {
    try {
      const who = await this.callers.require(req);
      if (who.staffLevel < SCENERY_STAFF_LEVEL) throw new Rejected(Status.FORBIDDEN, 'No tienes permiso');
      const { scenery, warnings } = await this.read();
      const counts = {
        objects: scenery.objects.length,
        labels: scenery.labels.length,
        pickups: scenery.pickups.length,
      };
      await this.db.query('INSERT INTO audit_logs (event_type, actor_character_id, metadata) VALUES ($1, $2, $3)', [
        'SCENERY_RELOAD',
        who.id,
        JSON.stringify({ ...counts, warnings: warnings.length }),
      ]);
      return {
        status: Status.OK,
        message: `Mapeo cargado: ${counts.objects} objetos, ${counts.labels} textos, ${counts.pickups} pickups`,
        scenery,
        warnings:
          warnings.length > MAX_WARNINGS_SENT
            ? [...warnings.slice(0, MAX_WARNINGS_SENT), `y ${warnings.length - MAX_WARNINGS_SENT} más (ver el log)`]
            : warnings,
      };
    } catch (err) {
      return refusal(err);
    }
  }

  /// Every *.map file, in name order. Read on each call: editing a file needs no restart.
  private async read() {
    const scenery = emptyScenery();
    const warnings: string[] = [];
    let files: string[] = [];
    try {
      files = (await readdir(this.directory)).filter((f) => f.endsWith('.map') && (AIRPORT_TEST || f !== TEST_MAP)).sort();
    } catch (err) {
      if ((err as NodeJS.ErrnoException).code !== 'ENOENT') throw err;
    }
    for (const file of files) {
      try {
        readMap(file, await readFile(join(this.directory, file), 'utf8'), scenery, warnings);
      } catch (err) {
        const code = (err as NodeJS.ErrnoException).code;
        if (!code) throw err;
        // One unreadable file must not take the rest of the city with it.
        warnings.push(`${file}: no se pudo leer (${code})`);
      }
    }
    for (const warning of warnings) this.logger.warn(warning);
    return { scenery, warnings };
  }
}
