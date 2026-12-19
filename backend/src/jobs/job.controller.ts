import { Controller, UseGuards } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { ServerSecretGuard } from '../infrastructure/server-secret.guard';
import { JobRequest, JobService } from './job.service';

@Controller()
@UseGuards(ServerSecretGuard)
export class JobController {
  constructor(private readonly jobs: JobService) {}

  @GrpcMethod('JobService', 'StartDelivery')
  start(data: JobRequest) {
    return this.jobs.startDelivery(data);
  }

  @GrpcMethod('JobService', 'CurrentDelivery')
  current(data: JobRequest) {
    return this.jobs.currentDelivery(data);
  }

  @GrpcMethod('JobService', 'FinishDelivery')
  finish(data: JobRequest) {
    return this.jobs.finishDelivery(data);
  }

  @GrpcMethod('JobService', 'CancelDelivery')
  cancel(data: JobRequest) {
    return this.jobs.cancelDelivery(data);
  }

  @GrpcMethod('JobService', 'ReportCondition')
  report(data: JobRequest) {
    return this.jobs.reportCondition(data);
  }

  @GrpcMethod('JobService', 'Offers')
  offers(data: JobRequest) {
    return this.jobs.offers(data);
  }

  @GrpcMethod('JobService', 'Hook')
  hook(data: JobRequest) {
    return this.jobs.hook(data);
  }

  @GrpcMethod('JobService', 'Land')
  land(data: JobRequest) {
    return this.jobs.land(data);
  }
}
