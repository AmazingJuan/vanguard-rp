import { CallHandler, ExecutionContext, Injectable, NestInterceptor } from '@nestjs/common';
import { tap } from 'rxjs';
import { OpsService } from './ops.service';

/// Times every gRPC call and counts the ones that blow up (refusals are answers).
@Injectable()
export class MetricsInterceptor implements NestInterceptor {
  constructor(private readonly ops: OpsService) {}

  intercept(context: ExecutionContext, next: CallHandler) {
    if (context.getType() !== 'rpc') return next.handle();
    const method = `${context.getClass().name.replace('Controller', '')}.${context.getHandler().name}`;
    const started = process.hrtime.bigint();
    const done = (failed: boolean) =>
      this.ops.metrics.record(method, Number(process.hrtime.bigint() - started) / 1e9, failed);
    return next.handle().pipe(tap({ next: () => done(false), error: () => done(true) }));
  }
}
