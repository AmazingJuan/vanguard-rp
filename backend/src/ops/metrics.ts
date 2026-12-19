/// Counters in memory, rendered in the Prometheus text format.
const BUCKETS = [0.005, 0.025, 0.1, 0.5, 2.5];

interface Method {
  calls: number;
  errors: number;
  seconds: number;
  buckets: number[];
}

export class Metrics {
  private readonly methods = new Map<string, Method>();
  private readonly gauges = new Map<string, number>();
  private window = { calls: 0, errors: 0 };

  record(method: string, seconds: number, failed: boolean) {
    const m = this.methods.get(method) ?? { calls: 0, errors: 0, seconds: 0, buckets: BUCKETS.map(() => 0) };
    m.calls++;
    m.seconds += seconds;
    BUCKETS.forEach((le, i) => seconds <= le && m.buckets[i]++);
    this.window.calls++;
    if (failed) {
      m.errors++;
      this.window.errors++;
    }
    this.methods.set(method, m);
  }

  set(name: string, value: number) {
    this.gauges.set(name, value);
  }

  /// Calls and failures since the last time this was asked.
  takeWindow() {
    const taken = this.window;
    this.window = { calls: 0, errors: 0 };
    return taken;
  }

  render(): string {
    const lines: string[] = [];
    for (const [name, value] of this.gauges) lines.push(`rp_${name} ${value}`);
    for (const [method, m] of this.methods) {
      const label = `method="${method}"`;
      lines.push(`rp_grpc_requests_total{${label}} ${m.calls}`, `rp_grpc_errors_total{${label}} ${m.errors}`);
      BUCKETS.forEach((le, i) => lines.push(`rp_grpc_seconds_bucket{${label},le="${le}"} ${m.buckets[i]}`));
      lines.push(
        `rp_grpc_seconds_bucket{${label},le="+Inf"} ${m.calls}`,
        `rp_grpc_seconds_sum{${label}} ${m.seconds.toFixed(6)}`,
        `rp_grpc_seconds_count{${label}} ${m.calls}`,
      );
    }
    return `${lines.join('\n')}\n`;
  }
}
