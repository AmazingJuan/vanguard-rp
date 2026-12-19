import { Module } from '@nestjs/common';
import { APP_INTERCEPTOR } from '@nestjs/core';
import { MetricsInterceptor } from './ops/metrics.interceptor';
import { OpsController, StatusController } from './ops/ops.controller';
import { OpsService } from './ops/ops.service';
import { AdminController } from './admin/admin.controller';
import { AdminService } from './admin/admin.service';
import { CallerService } from './auth/caller.service';
import { AuthController } from './auth/auth.controller';
import { AuthService } from './auth/auth.service';
import { CharacterController } from './character/character.controller';
import { CharacterService } from './character/character.service';
import { EconomyController } from './economy/economy.controller';
import { EconomyService } from './economy/economy.service';
import { DoorController } from './world/door.controller';
import { DoorService } from './world/door.service';
import { SceneryController } from './world/scenery.controller';
import { SceneryService } from './world/scenery.service';
import { BoardController } from './board/board.controller';
import { BoardService } from './board/board.service';
import { GuideController } from './guide/guide.controller';
import { GuideService } from './guide/guide.service';
import { JobController } from './jobs/job.controller';
import { JobService } from './jobs/job.service';
import { InventoryController } from './inventory/inventory.controller';
import { InventoryService } from './inventory/inventory.service';
import { VehicleController } from './vehicles/vehicle.controller';
import { VehicleService } from './vehicles/vehicle.service';
import { SupplyController } from './supply/supply.controller';
import { SupplyService } from './supply/supply.service';
import { ModerationController } from './moderation/moderation.controller';
import { ModerationService } from './moderation/moderation.service';
import { DatabaseService } from './infrastructure/database.service';
import { SessionService } from './auth/session.service';
import { TestUserSeeder } from './infrastructure/test-user.seeder';

@Module({
  controllers: [AuthController, CharacterController, AdminController, EconomyController, DoorController, InventoryController, JobController, VehicleController, SceneryController, GuideController, BoardController, SupplyController, ModerationController, OpsController, StatusController],
  providers: [DatabaseService, SessionService, CallerService, AuthService, CharacterService, TestUserSeeder, AdminService, EconomyService, DoorService, InventoryService, JobService, VehicleService, SceneryService, GuideService, BoardService, SupplyService, ModerationService, OpsService, { provide: APP_INTERCEPTOR, useClass: MetricsInterceptor }],
})
export class AppModule {}
