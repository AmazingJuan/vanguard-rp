import { Controller } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { CharacterService } from './character.service';

@Controller()
export class CharacterController {
  constructor(private readonly characterService: CharacterService) {}

  @GrpcMethod('CharacterService', 'ListCharacters')
  listCharacters(data: { accountId: string }) {
    return this.characterService.listCharacters(data.accountId);
  }

  @GrpcMethod('CharacterService', 'CreateCharacter')
  createCharacter(data: { accountId: string; name: string; skinId: number }) {
    return this.characterService.createCharacter(
      data.accountId,
      data.name,
      data.skinId,
    );
  }

  @GrpcMethod('CharacterService', 'LoadCharacter')
  loadCharacter(data: { accountId: string; characterId: string }) {
    return this.characterService.loadCharacter(data.accountId, data.characterId);
  }

  @GrpcMethod('CharacterService', 'SaveCharacterState')
  saveCharacterState(data: {
    characterId: string;
    health: number;
    armor: number;
    transform?: {
      position?: { x: number; y: number; z: number };
      angle?: number;
      interior?: number;
      virtualWorld?: number;
    };
  }) {
    return this.characterService.saveCharacterState(data);
  }
}
