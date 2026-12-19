import { Controller, UseGuards } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { ServerSecretGuard } from '../infrastructure/server-secret.guard';
import { AuthService, Credentials } from './auth.service';

@Controller()
@UseGuards(ServerSecretGuard)
export class AuthController {
  constructor(private readonly authService: AuthService) {}

  @GrpcMethod('AuthService', 'Ping')
  ping(data: { serverId: string }) {
    return {
      ok: true,
      message: `pong from NestJS backend (server=${data.serverId})`,
      serverTimeUnix: Math.floor(Date.now() / 1000),
    };
  }

  @GrpcMethod('AuthService', 'AccountExists')
  accountExists(data: { username: string }) {
    return this.authService.accountExists(data.username);
  }

  @GrpcMethod('AuthService', 'Register')
  register(data: Credentials) {
    return this.authService.register(data);
  }

  @GrpcMethod('AuthService', 'Login')
  login(data: Credentials) {
    return this.authService.login(data);
  }

  @GrpcMethod('AuthService', 'Logout')
  logout(data: { accountId: string; sessionToken: string }) {
    return this.authService.logout(data.accountId, data.sessionToken);
  }

  @GrpcMethod('AuthService', 'Heartbeat')
  heartbeat(data: { sessions: { accountId: string; sessionToken: string }[] }) {
    return this.authService.heartbeat(data.sessions);
  }

  @GrpcMethod('AuthService', 'ResetSessions')
  resetSessions(data: { serverId: string }) {
    return this.authService.resetSessions(data.serverId);
  }
}
