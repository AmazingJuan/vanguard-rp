import { Injectable, OnModuleDestroy } from '@nestjs/common';
import Redis from 'ioredis';

@Injectable()
export class RedisService implements OnModuleDestroy {
  private readonly client: Redis;

  constructor() {
    this.client = new Redis(process.env.REDIS_URL ?? 'redis://localhost:6379');
  }

  /// Acquires an online session lock so an account cannot connect twice simultaneously.
  async acquireSessionLock(
    accountId: string,
    token: string,
    ttlSeconds = 3600,
  ): Promise<boolean> {
    const res = await this.client.set(
      `session:account:${accountId}`,
      token,
      'EX',
      ttlSeconds,
      'NX',
    );
    return res === 'OK';
  }

  async releaseSessionLock(accountId: string, token: string): Promise<void> {
    const key = `session:account:${accountId}`;
    const current = await this.client.get(key);
    if (current === token) {
      await this.client.del(key);
    }
  }

  async onModuleDestroy() {
    await this.client.quit();
  }
}
