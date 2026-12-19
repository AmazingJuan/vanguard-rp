import { Module } from '@nestjs/common';
import { AdminController } from './admin/admin.controller';
import { AdminService } from './admin/admin.service';
import { AuthController } from './auth/auth.controller';
import { AuthService } from './auth/auth.service';
import { CharacterController } from './character/character.controller';
import { CharacterService } from './character/character.service';
import { DatabaseService } from './infrastructure/database.service';
import { SessionService } from './auth/session.service';
import { TestUserSeeder } from './infrastructure/test-user.seeder';

@Module({
  controllers: [AuthController, CharacterController, AdminController],
  providers: [DatabaseService, SessionService, AuthService, CharacterService, TestUserSeeder, AdminService],
})
export class AppModule {}
