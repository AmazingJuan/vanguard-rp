import { Controller, UseGuards } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { ServerSecretGuard } from '../infrastructure/server-secret.guard';
import { CreateDoorRequest, DoorRequest, DoorService, UseDoorRequest } from './door.service';

@Controller()
@UseGuards(ServerSecretGuard)
export class DoorController {
  constructor(private readonly doors: DoorService) {}

  @GrpcMethod('WorldService', 'ListDoors')
  list() {
    return this.doors.list();
  }

  @GrpcMethod('WorldService', 'DescribeDoor')
  describe(data: DoorRequest) {
    return this.doors.describe(data);
  }

  @GrpcMethod('WorldService', 'CreateDoor')
  create(data: CreateDoorRequest) {
    return this.doors.create(data);
  }

  @GrpcMethod('WorldService', 'UseDoor')
  use(data: UseDoorRequest) {
    return this.doors.use(data);
  }
}
