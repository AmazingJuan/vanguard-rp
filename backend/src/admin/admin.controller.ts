import { Controller, UseGuards } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { ServerSecretGuard } from '../infrastructure/server-secret.guard';
import { AdminService, AuthorizeRequest } from './admin.service';

@Controller()
@UseGuards(ServerSecretGuard)
export class AdminController {
  constructor(private readonly adminService: AdminService) {}

  @GrpcMethod('AdminService', 'Authorize')
  authorize(data: AuthorizeRequest) {
    return this.adminService.authorize(data);
  }
}
