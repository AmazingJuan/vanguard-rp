import { Controller } from '@nestjs/common';
import { GrpcMethod } from '@nestjs/microservices';
import { AuthService } from './auth.service';

@Controller()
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

  @GrpcMethod('AuthService', 'Register')
  register(data: { username: string; password: string; ipAddress: string }) {
    return this.authService.register(data.username, data.password, data.ipAddress);
  }

  @GrpcMethod('AuthService', 'Login')
  login(data: { username: string; password: string; ipAddress: string }) {
    return this.authService.login(data.username, data.password, data.ipAddress);
  }

  @GrpcMethod('AuthService', 'Logout')
  logout(data: { accountId: string; sessionToken: string }) {
    return this.authService.logout(data.accountId, data.sessionToken);
  }
}
