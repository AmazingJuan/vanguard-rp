import { Controller, UseGuards } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { ServerSecretGuard } from '../infrastructure/server-secret.guard';
import { SessionService } from '../auth/session.service';
import { CharacterService, CharacterState } from './character.service';
import { Status } from '../common/status';

interface Session {
  accountId: string;
  sessionToken: string;
}

@Controller()
@UseGuards(ServerSecretGuard)
export class CharacterController {
  constructor(
    private readonly characterService: CharacterService,
    private readonly sessions: SessionService,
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
    const valid = await this.sessions.holds(
      session.accountId,
      session.sessionToken,
    );
    return valid ? action() : { status: Status.SESSION_INVALID };
  }
}
