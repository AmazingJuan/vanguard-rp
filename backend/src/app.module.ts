import { Module } from '@nestjs/common';
import { AdminController } from './admin/admin.controller';
import { AdminService } from './admin/admin.service';
import { CallerService } from './auth/caller.service';
import { AuthController } from './auth/auth.controller';
import { AuthService } from './auth/auth.service';
import { CharacterController } from './character/character.controller';
import { CharacterService } from './character/character.service';
import { EconomyController } from './economy/economy.controller';
import { EconomyService } from './economy/economy.service';
import { DatabaseService } from './infrastructure/database.service';
import { SessionService } from './auth/session.service';
import { TestUserSeeder } from './infrastructure/test-user.seeder';

@Module({
  controllers: [AuthController, CharacterController, AdminController, EconomyController],
  providers: [DatabaseService, SessionService, CallerService, AuthService, CharacterService, TestUserSeeder, AdminService, EconomyService],
})
export class AppModule {}
