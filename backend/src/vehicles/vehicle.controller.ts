import { Controller, UseGuards } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { ServerSecretGuard } from '../infrastructure/server-secret.guard';
import {
  BuyVehicleRequest,
  MoveTrunkRequest,
  UseVehicleRequest,
  VehicleReport,
  VehicleRequest,
  VehicleService,
} from './vehicle.service';

@Controller()
@UseGuards(ServerSecretGuard)
export class VehicleController {
  constructor(private readonly vehicles: VehicleService) {}

  @GrpcMethod('VehicleService', 'ListVehicles')
  list() {
    return this.vehicles.list();
  }

  @GrpcMethod('VehicleService', 'ReportVehicles')
  report(data: { reports?: VehicleReport[] }) {
    return this.vehicles.report(data);
  }

  @GrpcMethod('VehicleService', 'DescribeVehicle')
  describe(data: VehicleRequest) {
    return this.vehicles.describe(data);
  }

  @GrpcMethod('VehicleService', 'UseVehicle')
  use(data: UseVehicleRequest) {
    return this.vehicles.use(data);
  }

  @GrpcMethod('VehicleService', 'BuyVehicle')
  buy(data: BuyVehicleRequest) {
    return this.vehicles.buy(data);
  }

  @GrpcMethod('VehicleService', 'GetTrunk')
  trunk(data: VehicleRequest) {
    return this.vehicles.trunk(data);
  }

  @GrpcMethod('VehicleService', 'MoveTrunk')
  move(data: MoveTrunkRequest) {
    return this.vehicles.moveTrunk(data);
  }
}
