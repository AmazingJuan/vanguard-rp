import { Controller, UseGuards } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { ServerSecretGuard } from '../infrastructure/server-secret.guard';
import { ModerationRequest, ModerationService } from './moderation.service';

@Controller()
@UseGuards(ServerSecretGuard)
export class ModerationController {
  constructor(private readonly moderation: ModerationService) {}

  @GrpcMethod('ModerationService', 'Report')
  report(data: ModerationRequest) {
    return this.moderation.report(data);
  }

  @GrpcMethod('ModerationService', 'OpenReports')
  openReports(data: ModerationRequest) {
    return this.moderation.openReports(data);
  }

  @GrpcMethod('ModerationService', 'CloseReport')
  closeReport(data: ModerationRequest) {
    return this.moderation.closeReport(data);
  }

  @GrpcMethod('ModerationService', 'Watch')
  watch(data: ModerationRequest) {
    return this.moderation.watch(data);
  }

  @GrpcMethod('ModerationService', 'Unwatch')
  unwatch(data: ModerationRequest) {
    return this.moderation.unwatch(data);
  }

  @GrpcMethod('ModerationService', 'Watchlist')
  watchlist(data: ModerationRequest) {
    return this.moderation.watchlist(data);
  }

  @GrpcMethod('ModerationService', 'History')
  history(data: ModerationRequest) {
    return this.moderation.history(data);
  }

  @GrpcMethod('ModerationService', 'Ban')
  ban(data: ModerationRequest) {
    return this.moderation.ban(data);
  }

  @GrpcMethod('ModerationService', 'Unban')
  unban(data: ModerationRequest) {
    return this.moderation.unban(data);
  }

  @GrpcMethod('ModerationService', 'SetStaffLevel')
  setStaffLevel(data: ModerationRequest) {
    return this.moderation.setStaffLevel(data);
  }

  @GrpcMethod('ModerationService', 'Arrived')
  arrived(data: ModerationRequest) {
    return this.moderation.arrived(data);
  }

  @GrpcMethod('ModerationService', 'Bug')
  bug(data: ModerationRequest) {
    return this.moderation.bug(data);
  }

  @GrpcMethod('ModerationService', 'Bugs')
  bugs(data: ModerationRequest) {
    return this.moderation.bugs(data);
  }
}
