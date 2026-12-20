import { Controller, UseGuards } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { ServerSecretGuard } from '../infrastructure/server-secret.guard';
import { WorkRequest, WorkService } from './work.service';

@Controller()
@UseGuards(ServerSecretGuard)
export class WorkController {
  constructor(private readonly work: WorkService) {}

  @GrpcMethod('WorkService', 'List')
  list(data: WorkRequest) {
    return this.work.list(data);
  }

  @GrpcMethod('WorkService', 'Start')
  start(data: WorkRequest) {
    return this.work.start(data);
  }

  @GrpcMethod('WorkService', 'Join')
  join(data: WorkRequest) {
    return this.work.join(data);
  }

  @GrpcMethod('WorkService', 'Current')
  current(data: WorkRequest) {
    return this.work.current(data);
  }

  @GrpcMethod('WorkService', 'Arrive')
  arrive(data: WorkRequest) {
    return this.work.arrive(data);
  }

  @GrpcMethod('WorkService', 'Leave')
  leave(data: WorkRequest) {
    return this.work.leave(data);
  }
}
