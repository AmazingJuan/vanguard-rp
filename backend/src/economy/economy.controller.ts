import { Controller, UseGuards } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { ServerSecretGuard } from '../infrastructure/server-secret.guard';
import { Caller, EconomyService, Transfer } from './economy.service';

@Controller()
@UseGuards(ServerSecretGuard)
export class EconomyController {
  constructor(private readonly economyService: EconomyService) {}

  @GrpcMethod('EconomyService', 'GetBalance')
  getBalance(data: Caller) {
    return this.economyService.balance(data);
  }

  @GrpcMethod('EconomyService', 'Pay')
  pay(data: Transfer) {
    return this.economyService.pay(data);
  }

  @GrpcMethod('EconomyService', 'ChargeDeath')
  chargeDeath(data: Caller & { idempotencyKey: string }) {
    return this.economyService.chargeDeath(data);
  }

  @GrpcMethod('EconomyService', 'Grant')
  grant(data: Transfer) {
    return this.economyService.grant(data);
  }
}
