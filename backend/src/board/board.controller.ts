import { Controller, UseGuards } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { Point } from '../jobs/job.rules';
import { Caller } from '../auth/caller.service';
import { ServerSecretGuard } from '../infrastructure/server-secret.guard';
import { BoardService, TalkRequest } from './board.service';

@Controller()
@UseGuards(ServerSecretGuard)
export class BoardController {
  constructor(private readonly board: BoardService) {}

  @GrpcMethod('BoardService', 'Get')
  get(data: Caller & { at?: Point }) {
    return this.board.get(data);
  }

  @GrpcMethod('BoardService', 'Neighbours')
  neighbours() {
    return this.board.neighbours();
  }

  @GrpcMethod('BoardService', 'Talk')
  talk(data: TalkRequest) {
    return this.board.talk(data);
  }

  @GrpcMethod('BoardService', 'ClaimGoal')
  claimGoal(data: Caller) {
    return this.board.claimGoal(data);
  }
}
