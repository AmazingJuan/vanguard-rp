import { Controller, UseGuards } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { ServerSecretGuard } from '../infrastructure/server-secret.guard';
import { AdminService, AuthorizeRequest, CheatRequest } from './admin.service';

@Controller()
@UseGuards(ServerSecretGuard)
export class AdminController {
  constructor(private readonly adminService: AdminService) {}

  @GrpcMethod('AdminService', 'Authorize')
  authorize(data: AuthorizeRequest) {
    return this.adminService.authorize(data);
  }

  @GrpcMethod('AdminService', 'ReportCheat')
  reportCheat(data: CheatRequest) {
    return this.adminService.reportCheat(data);
  }
}
