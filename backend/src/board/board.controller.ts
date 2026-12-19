import { Controller, UseGuards } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { Caller } from '../auth/caller.service';
import { ServerSecretGuard } from '../infrastructure/server-secret.guard';
import { BoardService } from './board.service';

@Controller()
@UseGuards(ServerSecretGuard)
export class BoardController {
  constructor(private readonly board: BoardService) {}

  @GrpcMethod('BoardService', 'Get')
  get(data: Caller) {
    return this.board.get(data);
  }
}
