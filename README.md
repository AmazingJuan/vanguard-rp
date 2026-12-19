# RP Platform (open.mp C++20 + NestJS gRPC + PostgreSQL/Redis)

Monorepo de arquitectura desacoplada en 3 capas:

- `proto/`: Contratos gRPC compartidos (`auth`, `character`, `common`).
- `game-server/`: Componente nativo C++20 para `open.mp` con puente asíncrono (`AsyncDispatcher`), máquina de estados (`PlayerSession`) y lógica de dominio testeable sin levantar el servidor de juego.
- `backend/`: Servicio NestJS (gRPC en `:50051` + HTTP en `:3000`) con `argon2`, `pg` y `ioredis` (locks distribuidos de sesión).
- `infra/`: Docker Compose con PostgreSQL 16, Redis 7 y NATS.

## Arranque rápido

### 1. Infraestructura (PostgreSQL + Redis + NATS)
```bash
cd infra
docker compose up -d
```
Las tablas iniciales (`backend/migrations/001_init.sql`) se crean automáticamente al iniciar Postgres por primera vez.

### 2. Backend NestJS
```bash
cd backend
cp .env.example .env
npm install
npm run start:dev
```

### 3. Game Server (C++20)
Para compilar los tests unitarios de dominio sin necesitar `open.mp-sdk`:
```bash
cd game-server
cmake -B build -DCMAKE_TOOLCHAIN_FILE=<ruta-a-vcpkg>/scripts/buildsystems/vcpkg.cmake
cmake --build build
ctest --test-dir build --output-on-failure
```

Para compilar el componente `.dll` / `.so` de `open.mp`, añade `-DOMP_SDK_DIR=<ruta-a-open.mp-sdk>`.
