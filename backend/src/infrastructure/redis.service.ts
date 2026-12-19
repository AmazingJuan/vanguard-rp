import { Injectable, OnModuleDestroy } from '@nestjs/common';
import Redis from 'ioredis';

/// The game server renews its sessions every 30 s (see Heartbeat).
export const SESSION_TTL_SECONDS = Number(process.env.SESSION_TTL_SECONDS ?? 90);

const lockKey = (accountId: string) => `session:account:${accountId}`;
const serverKey = (serverId: string) => `session:server:${serverId}`;

// Lock value is "<serverId>|<token>". Scripts keep check-and-act atomic.
const OWNS = `local v = redis.call('GET', KEYS[1])
if not v or string.sub(v, -(#ARGV[1] + 1)) ~= '|' .. ARGV[1] then return 0 end`;

const RELEASE = `${OWNS}
return redis.call('DEL', KEYS[1])`;

const REFRESH = `${OWNS}
return redis.call('EXPIRE', KEYS[1], ARGV[2])`;

const RELEASE_SERVER = `local n = 0
for _, id in ipairs(redis.call('SMEMBERS', KEYS[1])) do
  local key = 'session:account:' .. id
  local v = redis.call('GET', key)
  if v and string.sub(v, 1, #ARGV[1] + 1) == ARGV[1] .. '|' then
    n = n + redis.call('DEL', key)
  end
end
redis.call('DEL', KEYS[1])
return n`;

@Injectable()
export class RedisService implements OnModuleDestroy {
  private readonly client: Redis;

  constructor() {
    this.client = new Redis(process.env.REDIS_URL ?? 'redis://localhost:6379');
  }

  /// Acquires an online session lock so an account cannot connect twice simultaneously.
  async acquireSessionLock(
    accountId: string,
    serverId: string,
    token: string,
  ): Promise<boolean> {
    const res = await this.client.set(
      lockKey(accountId),
      `${serverId}|${token}`,
      'EX',
      SESSION_TTL_SECONDS,
      'NX',
    );
    if (res !== 'OK') return false;
    await this.client.sadd(serverKey(serverId), accountId);
    return true;
  }

  async holdsSessionLock(accountId: string, token: string): Promise<boolean> {
    if (!token) return false;
    const value = await this.client.get(lockKey(accountId));
    return value?.endsWith(`|${token}`) ?? false;
  }

  async refreshSessionLock(accountId: string, token: string): Promise<boolean> {
    const res = await this.client.eval(
      REFRESH,
      1,
      lockKey(accountId),
      token,
      SESSION_TTL_SECONDS,
    );
    return res === 1;
  }

  async releaseSessionLock(accountId: string, token: string): Promise<void> {
    await this.client.eval(RELEASE, 1, lockKey(accountId), token);
  }

  async releaseServerSessions(serverId: string): Promise<number> {
    return Number(
      await this.client.eval(RELEASE_SERVER, 1, serverKey(serverId), serverId),
    );
  }

  async onModuleDestroy() {
    await this.client.quit();
  }
}
