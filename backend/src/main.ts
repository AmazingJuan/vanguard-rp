import { NestFactory } from '@nestjs/core';
import { MicroserviceOptions, Transport } from '@nestjs/microservices';
import { readdirSync } from 'fs';
import { join } from 'path';
import { AppModule } from './app.module';

async function bootstrap() {
  const app = await NestFactory.create(AppModule);

  const protoRoot = join(__dirname, '..', '..', 'proto');
  const services = readdirSync(protoRoot).filter((name) => name !== 'common');
  app.connectMicroservice<MicroserviceOptions>({
    transport: Transport.GRPC,
    options: {
      // Every service lives in proto/<name>/<name>.proto as package rp.<name>.
      package: services.map((name) => `rp.${name}`),
      protoPath: services.map((name) => join(protoRoot, name, `${name}.proto`)),
      loader: {
        includeDirs: [protoRoot],
        // Sin esto los valores en cero (vida, chaleco, interior) llegan como ausentes.
        defaults: true,
      },
      url: process.env.GRPC_BIND_ADDRESS ?? '127.0.0.1:50051',
    },
  }, { inheritAppConfig: true }); // so the metrics interceptor sees gRPC calls

  await app.startAllMicroservices();
  await app.listen(
    Number(process.env.HTTP_PORT ?? 3000),
    process.env.HTTP_BIND_HOST ?? '127.0.0.1',
  );
}

bootstrap();
