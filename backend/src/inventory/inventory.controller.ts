import { Controller, UseGuards } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { Caller } from '../auth/caller.service';
import { ServerSecretGuard } from '../infrastructure/server-secret.guard';
import { RoundsLeft } from './armoury';
import { InventoryService, ItemRequest, TradeRequest } from './inventory.service';

@Controller()
@UseGuards(ServerSecretGuard)
export class InventoryController {
  constructor(private readonly inventory: InventoryService) {}

  @GrpcMethod('InventoryService', 'GetInventory')
  get(data: Caller) {
    return this.inventory.inventory(data);
  }

  @GrpcMethod('InventoryService', 'UseItem')
  use(data: ItemRequest) {
    return this.inventory.use(data);
  }

  @GrpcMethod('InventoryService', 'GiveItem')
  give(data: ItemRequest) {
    return this.inventory.give(data);
  }

  @GrpcMethod('InventoryService', 'DropItem')
  drop(data: ItemRequest) {
    return this.inventory.drop(data);
  }

  @GrpcMethod('InventoryService', 'PickUp')
  pickUp(data: Caller & { groundId: number }) {
    return this.inventory.pickUp(data);
  }

  @GrpcMethod('InventoryService', 'OpenCrate')
  crate(data: Caller & { groundId: number }) {
    return this.inventory.crate(data);
  }

  @GrpcMethod('InventoryService', 'MoveCrate')
  moveCrate(data: Caller & { groundId: number; into: boolean; quantity: number }) {
    return this.inventory.moveCrate(data);
  }

  @GrpcMethod('InventoryService', 'SyncWeapons')
  syncWeapons(data: Caller & { left?: RoundsLeft[] }) {
    return this.inventory.syncWeapons(data);
  }

  @GrpcMethod('InventoryService', 'ListCreatable')
  creatable(data: Caller) {
    return this.inventory.creatable(data);
  }

  @GrpcMethod('InventoryService', 'CreateItem')
  create(data: ItemRequest) {
    return this.inventory.create(data);
  }

  @GrpcMethod('InventoryService', 'ListGround')
  ground() {
    return this.inventory.ground();
  }

  @GrpcMethod('InventoryService', 'GetShop')
  shop(data: Caller & { doorId: number }) {
    return this.inventory.shop(data);
  }

  @GrpcMethod('InventoryService', 'Buy')
  buy(data: TradeRequest) {
    return this.inventory.buy(data);
  }

  @GrpcMethod('InventoryService', 'Sell')
  sell(data: TradeRequest) {
    return this.inventory.sell(data);
  }
}
