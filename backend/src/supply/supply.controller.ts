import { Controller, UseGuards } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { ServerSecretGuard } from '../infrastructure/server-secret.guard';
import { SupplyRequest, SupplyService } from './supply.service';

@Controller()
@UseGuards(ServerSecretGuard)
export class SupplyController {
  constructor(private readonly supply: SupplyService) {}

  @GrpcMethod('SupplyService', 'Harvest')
  harvest(data: SupplyRequest) {
    return this.supply.harvest(data);
  }

  @GrpcMethod('SupplyService', 'StartFreight')
  start(data: SupplyRequest) {
    return this.supply.startFreight(data);
  }

  @GrpcMethod('SupplyService', 'CurrentFreight')
  current(data: SupplyRequest) {
    return this.supply.currentFreight(data);
  }

  @GrpcMethod('SupplyService', 'FinishFreight')
  finish(data: SupplyRequest) {
    return this.supply.finishFreight(data);
  }

  @GrpcMethod('SupplyService', 'CancelFreight')
  cancel(data: SupplyRequest) {
    return this.supply.cancelFreight(data);
  }
}
