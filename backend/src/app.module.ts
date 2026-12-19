import { Module } from '@nestjs/common';
import { AuthController } from './auth/auth.controller';
import { AuthService } from './auth/auth.service';
import { CharacterController } from './character/character.controller';
import { CharacterService } from './character/character.service';
import { DatabaseService } from './infrastructure/database.service';
import { RedisService } from './infrastructure/redis.service';

@Module({
  controllers: [AuthController, CharacterController],
  providers: [DatabaseService, RedisService, AuthService, CharacterService],
})
export class AppModule {}
