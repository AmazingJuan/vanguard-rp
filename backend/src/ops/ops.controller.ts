import { Controller, Get, Header, ServiceUnavailableException, UseGuards } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { Status } from '../common/status';
import { ServerSecretGuard } from '../infrastructure/server-secret.guard';
import { HealthReport, OpsService } from './ops.service';

@Controller()
@UseGuards(ServerSecretGuard)
export class OpsController {
  constructor(private readonly ops: OpsService) {}

  @GrpcMethod('OpsService', 'ReportHealth')
  report(data: HealthReport) {
    this.ops.report(data);
    return { status: Status.OK };
  }
}

/// Plain HTTP, which only listens inside the backend's container.
@Controller()
export class StatusController {
  constructor(private readonly ops: OpsService) {}

  @Get('health')
  async health() {
    if (!(await this.ops.databaseUp())) throw new ServiceUnavailableException('database');
    return { ok: true };
  }

  @Get('metrics')
  @Header('content-type', 'text/plain; version=0.0.4')
  metrics() {
    return this.ops.metrics.render();
  }
}
