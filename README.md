# RP Platform (open.mp C++20 + NestJS gRPC + PostgreSQL/Redis)

Monorepo de arquitectura desacoplada en 3 capas:

- `proto/`: Contratos gRPC compartidos (`auth`, `character`, `common`).
- `game-server/`: Componente C++20 para `open.mp` (32 bits), con `AsyncDispatcher`, sesiones y lógica de dominio testeable.
- `backend/`: Servicio NestJS (gRPC `:50051`) con `argon2` y PostgreSQL. **Las reglas de roleplay viven aquí**:
  el game server solo muestra, pregunta y ejecuta lo que el backend autoriza.
- `infra/`: Docker Compose con todo el entorno.

## Arranque rápido

Solo hace falta Docker.

```bash
git submodule update --init --recursive
cp infra/.env.example infra/.env   # rellenar las dos claves (openssl rand -hex 24)
cd infra
docker compose up -d --build
```

El servidor queda en `localhost:7777` (UDP) y no se anuncia en la lista pública.
En los logs (`docker compose logs game`) debe aparecer `[rp] pong from NestJS backend`.

El backend aplica al arrancar los archivos pendientes de `backend/migrations/` (en orden de nombre).
Para cambiar el esquema se añade un archivo nuevo; los ya aplicados no se editan.
Si ya tenías el volumen de Postgres, sus credenciales no cambian al editar `.env`.

## Usuario de prueba

Con `SEED_TEST_USER=true` en `infra/.env` existe siempre:

| Nick en el cliente | Contraseña | Personaje |
|---|---|---|
| `Prueba` (staff) | `prueba123` | `Carlos_Prueba` |
| `Prueba2` (llega como nueva) | `prueba123` | `Ana_Prueba` |

Junto al punto de aparición quedan cuatro puertas de ejemplo: **Bar del Aeropuerto**, **Súper del
Aeropuerto**, **Ropa del Aeropuerto** y **Casa de prueba** (en venta por $1500). `Prueba` lleva bocadillos, un botiquín y
una caña.

No activarlo en producción: la contraseña es pública.

## En el juego

Al conectar se pide contraseña (o registro si el nick no tiene cuenta) y luego el personaje.
La posición se guarda al salir y cada 30 segundos.

Los menús, la mochila y la tienda son ventanas propias que se usan con el ratón (**Esc** cierra).
`/menus` cambia a las ventanas clásicas del juego.

### Primeros pasos

Un personaje nuevo va de la mano una línea a la vez, con la meta siempre en pantalla: saludar en el
chat, ir a la central (marcada en el radar) y entregar el primer paquete, que va a la dirección más
cercana. `/guia` repite el paso y `/guia saltar` la quita. Al reiniciar el entorno de desarrollo,
`Prueba2` vuelve a ser nueva.

`/ayuda` (o **Y** → Ayuda) dice qué se puede hacer donde estás. `/duda texto` pregunta a todo el
servidor y `/dudas` oculta o muestra ese canal.

Con la tecla **Y** (a pie) se abre lo que se puede hacer donde estás: saludar, identificarte o dar
dinero a quien tengas al lado, ver tu dinero y usar el GPS. Los comandos quedan como atajo.

### Puertas y propiedades

El staff (rango 2) crea una puerta desde la calle con `/puerta`: nombre e interior. Se cruza con
**F**; con **Y** se compra, se cierra con llave, se dan copias, se vende (devuelve la mitad) o, si
eres staff, se le pone precio o se borra. Desde dentro siempre se puede salir.

### Mochila y tiendas

Con **N** se abre la mochila: usar, dar o tirar. Lo que está en el suelo se recoge con **Y** (dura
una hora). Toda puerta que lleve a un 24/7, pizzería, hamburguesería, bar o tienda de armas es una
tienda: se compra y vende desde dentro con **Y**. Morir cuesta $100 de hospital.

En las **tiendas de ropa** cada conjunto se ve en 3D; lo comprado queda en tu armario y ponértelo de
nuevo es gratis.

### Vehículos

Se compran en el **concesionario** (hasta 2, uno de cada modelo). Todos los sitios salen en `/gps`.
Junto a tu vehículo, **Y** → cerrar o abrir, maletero, repostar (en una gasolinera), reparar (en el
taller), dar o anular copias de la llave y venderlo en el concesionario (devuelve la mitad).

El motor arranca solo al ponerte al volante si tienes llave; `/motor` lo apaga o enciende. La
gasolina se gasta al conducir y los daños se conservan. Un vehículo destrozado, o que dejaste lejos,
se recupera en el **depósito municipal** pagando la grúa ($150). Con el maletero abierto cualquiera
puede llevarse lo que hay dentro.

`Prueba` tiene un Premier con 20 L junto al punto de aparición (nace cerrado con llave).

### Mapeo

Objetos, textos y pickups salen de `maps/*.map` y solo existen para quien está cerca. Tras editar un
archivo basta con `/mapas`. Formato y límites en [`docs/mapas.md`](docs/mapas.md).

De ejemplo, junto al punto de aparición hay bancos, un cartel y tres conos con un texto que
desaparecen al alejarse 40 m.

### Trabajos

Los dos se encuentran en `/gps` y suben de nivel al repetirlos.

- **Reparto:** en la central (junto al aeropuerto), **Y** → te prestan una moto y marcan el destino.
  Paga según la distancia.
- **Pesca:** con una caña (24/7), en el muelle, **Y** → Pescar. Cuando pique, **espacio**. El pescado
  se vende en los 24/7.

### Cadena de comida

Las tiendas se quedan sin comida. En el **almacén de alimentos** (`/gps`), **Y** → preparar cajas
(o `/caja`), o llevar un camión cargado a la tienda que más lo necesite. La tienda muestra cuántas
raciones le quedan. El Súper del Aeropuerto arranca casi vacío para probarlo.

| Comando | Qué hace |
|---|---|
| texto normal | Hablar (20 m) |
| `/me`, `/do` | Acciones y descripciones |
| `/g`, `/s` | Gritar (35 m), susurrar (4 m) |
| `/b` | Fuera de rol, local |
| `/ayuda` | Qué hacer donde estás, teclas y comandos |
| `/duda texto`, `/dudas` | Preguntar a todos; ocultar o ver las dudas |
| `/guia`, `/guia saltar` | Repetir o quitar la guía de primeros pasos |
| `/gps` | Marcar un sitio en el radar |
| `/motor` | Encender o apagar el motor |
| `/pescar` | Lanzar el sedal en el muelle |
| `/caja` | Preparar una caja en el almacén de alimentos |
| `/inv` | Abrir la mochila |
| `/puerta` | Staff: crear una puerta donde estás |
| `/mapas` | Staff: volver a leer los archivos de `maps/` |
| `/dinero` | Efectivo y banco |
| `/pagar id cantidad` | Entregar efectivo a alguien a tu lado |
| `/dardinero id cantidad` | Staff: crear dinero (ver `docs/economia.md`) |
| `/kick id motivo`, `/ban id horas motivo` | Staff: expulsar, suspender |
| `/reglas`, `/bug texto` | Reglas de la ciudad; avisar de un fallo (`/bugs` para el staff) |
| `/reportar id motivo` | Avisar al staff (también **Y** junto a la persona) |
| `/reportes` | Staff: cola de reportes; ir, observar o cerrar |
| `/espectar id`, `/espectar` | Staff: observar a alguien y volver |
| `/historial nombre` | Staff: sanciones y trampas de una cuenta |
| `/vigilar nombre motivo`, `/novigilar nombre`, `/vigilados` | Staff: lista de vigilancia; avisa al entrar |
| `/bannick nombre horas motivo`, `/desban nombre` | Staff (rango 2): suspender o perdonar, conectado o no |
| `/rango nombre nivel` | Staff (rango 3): dar o quitar rango |
| `/ir id`, `/traer id` | Staff: ir a alguien, traerlo |
| `/tp`, `/tp sitio` | Staff: teletransportarse (hospital, muelle, central, súper, casa…) |
| `/matarme` | Staff: morir, para probar la reaparición |

## Tests

Los tests C++ se ejecutan al construir la imagen `game`.
Los de integración del backend se ejecutan contra el entorno levantado (desde la raíz del repo):

```bash
(cd backend && npm ci)
set -a; . infra/.env; set +a
docker run --rm --network infra_default --security-opt label=disable \
  -e GRPC_SHARED_SECRET -e BACKEND_ADDRESS=backend:50051 \
  -v "$PWD:/repo:ro" -w /repo/backend node:24-bookworm-slim node --test 'test/*.test.js'
```
