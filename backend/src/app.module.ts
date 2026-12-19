import { Module } from '@nestjs/common';
import { AuthController } from './auth/auth.controller';
import { AuthService } from './auth/auth.service';
import { CharacterController } from './character/character.controller';
import { CharacterService } from './character/character.service';
import { DatabaseService } from './infrastructure/database.service';
import { RedisService } from './infrastructure/redis.service';
import { TestUserSeeder } from './infrastructure/test-user.seeder';

@Module({
  controllers: [AuthController, CharacterController],
  providers: [DatabaseService, RedisService, AuthService, CharacterService, TestUserSeeder],
})
export class AppModule {}
