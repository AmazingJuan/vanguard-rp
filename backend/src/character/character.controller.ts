import { Controller, UseGuards } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { ServerSecretGuard } from '../infrastructure/server-secret.guard';
import { RedisService } from '../infrastructure/redis.service';
import { CharacterService, CharacterState } from './character.service';

const STATUS_SESSION_INVALID = 8;

interface Session {
  accountId: string;
  sessionToken: string;
}

@Controller()
@UseGuards(ServerSecretGuard)
export class CharacterController {
  constructor(
    private readonly characterService: CharacterService,
    private readonly redis: RedisService,
  ) {}

  @GrpcMethod('CharacterService', 'ListCharacters')
  listCharacters(data: Session) {
    return this.withSession(data, () =>
      this.characterService.listCharacters(data.accountId),
    );
  }

  @GrpcMethod('CharacterService', 'CreateCharacter')
  createCharacter(data: Session & { name: string; skinId: number }) {
    return this.withSession(data, () =>
      this.characterService.createCharacter(data.accountId, data.name, data.skinId),
    );
  }

  @GrpcMethod('CharacterService', 'LoadCharacter')
  loadCharacter(data: Session & { characterId: string }) {
    return this.withSession(data, () =>
      this.characterService.loadCharacter(data.accountId, data.characterId),
    );
  }

  @GrpcMethod('CharacterService', 'SaveCharacterState')
  saveCharacterState(data: Session & CharacterState) {
    return this.withSession(data, () =>
      this.characterService.saveCharacterState(data.accountId, data),
    );
  }

  private async withSession<T>(session: Session, action: () => Promise<T>) {
    const valid = await this.redis.holdsSessionLock(
      session.accountId,
      session.sessionToken,
    );
    return valid ? action() : { status: STATUS_SESSION_INVALID };
  }
}
