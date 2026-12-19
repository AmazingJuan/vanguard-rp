import { Controller, UseGuards } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { ServerSecretGuard } from '../infrastructure/server-secret.guard';
import { GuideRequest, GuideService } from './guide.service';

@Controller()
@UseGuards(ServerSecretGuard)
export class GuideController {
  constructor(private readonly guide: GuideService) {}

  @GrpcMethod('GuideService', 'Advance')
  advance(data: GuideRequest) {
    return this.guide.advance(data);
  }
}
