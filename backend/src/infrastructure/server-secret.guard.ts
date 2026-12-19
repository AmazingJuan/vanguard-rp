import { CanActivate, ExecutionContext, Injectable } from '@nestjs/common';
import { RpcException } from '@nestjs/microservices';
import { status, Metadata } from '@grpc/grpc-js';
import { createHash, timingSafeEqual } from 'crypto';

const MIN_SECRET_LENGTH = 16;

const digest = (value: string) => createHash('sha256').update(value).digest();

/// Only game servers that know GRPC_SHARED_SECRET may call the backend.
@Injectable()
export class ServerSecretGuard implements CanActivate {
  private readonly expected: Buffer;

  constructor() {
    const secret = process.env.GRPC_SHARED_SECRET ?? '';
    if (secret.length < MIN_SECRET_LENGTH) {
      throw new Error(
        `GRPC_SHARED_SECRET must have at least ${MIN_SECRET_LENGTH} characters`,
      );
    }
    this.expected = digest(secret);
  }

  canActivate(context: ExecutionContext): boolean {
    const metadata = context.switchToRpc().getContext<Metadata>();
    const given = String(metadata.get('x-server-secret')[0] ?? '');
    if (!timingSafeEqual(digest(given), this.expected)) {
      throw new RpcException({
        code: status.UNAUTHENTICATED,
        message: 'Invalid server secret',
      });
    }
    return true;
  }
}
