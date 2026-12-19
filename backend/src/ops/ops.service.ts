import { Injectable, Logger, OnApplicationBootstrap, OnModuleDestroy } from '@nestjs/common';
import { readdir, stat } from 'fs/promises';
import { join } from 'path';
import { DatabaseService } from '../infrastructure/database.service';
import { Metrics } from './metrics';
import { changes, problems } from './ops.rules';

export interface HealthReport {
  serverId: string;
  players: number;
  tickAvgMs: number;
  tickMaxMs: number;
  backendErrors: number;
}

const CHECK_EVERY_MS = 30_000;

/// Keeps the numbers and, every half minute, says out loud what broke or recovered.
@Injectable()
export class OpsService implements OnApplicationBootstrap, OnModuleDestroy {
  readonly metrics = new Metrics();
  private readonly logger = new Logger('Alerts');
  private lastReport: number | null = null;
  private tickMax = 0;
  private active: Record<string, string> = {};
  private timer?: NodeJS.Timeout;

  constructor(private readonly db: DatabaseService) {}

  onApplicationBootstrap() {
    this.timer = setInterval(() => void this.check().catch((e) => this.logger.error(e)), CHECK_EVERY_MS);
  }

  onModuleDestroy() {
    clearInterval(this.timer);
  }

  report(r: HealthReport) {
    this.lastReport = Date.now();
    this.tickMax = Math.max(this.tickMax, r.tickMaxMs);
    this.metrics.set('players_online', r.players);
    this.metrics.set('game_tick_avg_ms', r.tickAvgMs);
    this.metrics.set('game_tick_max_ms', r.tickMaxMs);
    this.metrics.set('game_backend_errors', r.backendErrors);
  }

  async databaseUp() {
    return this.db.query('SELECT 1').then(
      () => true,
      () => false,
    );
  }

  async check() {
    const { calls, errors } = this.metrics.takeWindow();
    const now = problems({
      databaseUp: await this.databaseUp(),
      gameSilence: this.lastReport === null ? null : (Date.now() - this.lastReport) / 1000,
      tickMaxMs: this.tickMax,
      calls,
      errors,
      backupHours: await this.backupHours(),
    });
    this.tickMax = 0;
    const news = changes(this.active, now);
    this.active = now;
    for (const line of news) await this.announce(line);
  }

  private async backupHours(): Promise<number | null | undefined> {
    const dir = process.env.BACKUP_DIR;
    if (!dir) return undefined;
    const files = (await readdir(dir).catch(() => [] as string[])).filter((f) => f.endsWith('.dump'));
    const times = await Promise.all(files.map(async (f) => (await stat(join(dir, f))).mtimeMs));
    return times.length ? (Date.now() - Math.max(...times)) / 3_600_000 : null;
  }

  private async announce(line: string) {
    this.logger.warn(line);
    const url = process.env.ALERT_WEBHOOK_URL;
    if (!url) return;
    // `content` is what Discord webhooks read.
    await fetch(url, {
      method: 'POST',
      headers: { 'content-type': 'application/json' },
      body: JSON.stringify({ content: line }),
      signal: AbortSignal.timeout(5000),
    }).catch((e) => this.logger.error(`No se pudo enviar la alerta: ${e.message}`));
  }
}
