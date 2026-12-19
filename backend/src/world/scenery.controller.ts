import { Controller, UseGuards } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { Caller } from '../auth/caller.service';
import { ServerSecretGuard } from '../infrastructure/server-secret.guard';
import { SceneryService } from './scenery.service';

@Controller()
@UseGuards(ServerSecretGuard)
export class SceneryController {
  constructor(private readonly scenery: SceneryService) {}

  @GrpcMethod('SceneryService', 'LoadScenery')
  load() {
    return this.scenery.load();
  }

  @GrpcMethod('SceneryService', 'ReloadScenery')
  reload(data: Caller) {
    return this.scenery.reload(data);
  }
}
