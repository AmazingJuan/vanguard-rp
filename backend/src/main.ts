import { NestFactory } from '@nestjs/core';
import { MicroserviceOptions, Transport } from '@nestjs/microservices';
import { join } from 'path';
import { AppModule } from './app.module';

async function bootstrap() {
  const app = await NestFactory.create(AppModule);

  const protoRoot = join(__dirname, '..', '..', 'proto');
  app.connectMicroservice<MicroserviceOptions>({
    transport: Transport.GRPC,
    options: {
      package: ['rp.auth', 'rp.character', 'rp.admin'],
      protoPath: [
        join(protoRoot, 'auth', 'auth.proto'),
        join(protoRoot, 'character', 'character.proto'),
        join(protoRoot, 'admin', 'admin.proto'),
      ],
      loader: {
        includeDirs: [protoRoot],
        // Sin esto los valores en cero (vida, chaleco, interior) llegan como ausentes.
        defaults: true,
      },
      url: process.env.GRPC_BIND_ADDRESS ?? '127.0.0.1:50051',
    },
  });

  await app.startAllMicroservices();
  await app.listen(
    Number(process.env.HTTP_PORT ?? 3000),
    process.env.HTTP_BIND_HOST ?? '127.0.0.1',
  );
}

bootstrap();
