/// Sliding window counter kept in memory: enough for a single backend instance.
export class RateLimiter {
  private readonly hits = new Map<string, number[]>();

  constructor(
    private readonly max: number,
    private readonly windowMs: number,
    private readonly now: () => number = Date.now,
  ) {}

  /// Counts an attempt; false once the key has used them all.
  attempt(key: string): boolean {
    const since = this.now() - this.windowMs;
    const recent = (this.hits.get(key) ?? []).filter((t) => t > since);
    const allowed = recent.length < this.max;
    if (allowed) recent.push(this.now());
    this.hits.set(key, recent);
    return allowed;
  }

  reset(key: string): void {
    this.hits.delete(key);
  }
}
