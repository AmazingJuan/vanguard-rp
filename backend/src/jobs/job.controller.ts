import { Controller, UseGuards } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { ServerSecretGuard } from '../infrastructure/server-secret.guard';
import { JobRequest, JobService } from './job.service';

@Controller()
@UseGuards(ServerSecretGuard)
export class JobController {
  constructor(private readonly jobs: JobService) {}

  @GrpcMethod('JobService', 'Cast')
  cast(data: JobRequest) {
    return this.jobs.cast(data);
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
