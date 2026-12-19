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
una caña. `Prueba` entra además con un encargo en su segundo paso (los peces ya pescados, faltan vender), una
racha de dos días y algo hecho de la meta de la semana, para ver el tablón con progreso.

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

`/ayuda` (o **Y** mantenida → Ayuda) dice qué se puede hacer donde estás. `/duda texto` pregunta a todo el
servidor y `/dudas` oculta o muestra ese canal.

Los **sitios con algo que hacer** (central de reparto, almacén, concesionario, depósito, el mostrador
de una tienda) tienen un icono y un texto flotante que dicen qué hacen: **pisa el icono a pie** y se
abre su ventana, una sola vez; para que vuelva a abrirse hay que salir y volver a entrar (aparecer,
teletransportarse o cruzar una puerta ya dentro no cuenta). No se abre al volante, pescando ni con
otra ventana abierta.

La tecla **Y** (a pie) queda para lo que está a tu lado: **tócala** para cruzar la puerta (igual que
**F**), hablar con un vecino, recoger lo que hay a tus pies, lanzar o recoger el sedal en el muelle, o
abrir el menú de tu vehículo. **Apunta a otra persona y toca Y**: saludar, dar dinero, enseñar la
identificación o reportar. **Manténla** (~0,4 s) y se abre la lista con todo (también el menú de la
puerta, y lo mismo de las personas por si no puedes apuntar). Una línea «Y  Entrar a Casa» dice qué
hará el toque, con «mantén: más» si la lista tiene más cosas del lugar; no se ve al volante ni con
una ventana abierta. Los comandos quedan como atajo.

Lo que haces con el cuerpo (meter un paquete en la moto, recoger o tirar algo, lanzar el sedal, sacar
un pez, enseñar la identificación, abrir el maletero, reparar) sale solo como una línea de rol cerca
(«* Carlos mete el paquete en la moto *»), como mucho una cada 3 s por persona.

### Encargos, vecinos, tablón y paga

Todo lo que haces (repartos, cajas, cargamentos, pesca, comprar comida, vender pescado, repostar,
reparar, estrenar ropa, dejar caducar un paquete) queda anotado. De ahí salen el nivel, los encargos
y el tablón. El backend decide todo; el juego pinta.

- **Nivel:** la experiencia sale de trabajar (reparto 10, transporte 20, caja 2, pez 3). Sube de 1 a
  50 con `50·n·(n−1)`; no da ventaja en combate. Al subir sale una tarjeta con lo que se abre (solo
  lo que ya se puede jugar); desde el nivel 10, el título «Conocido en la ciudad».
- **Vecinos:** cinco personas fijas (Doña Marta, Chucho, Don Aurelio, Yesenia y el Profe Iván) con
  nombre sobre la cabeza. Con tocar **Y** a su lado («Hablar con …») saluda según la hora, el clima y cuánto les
  has ayudado, y cuentan su encargo; si el paso tiene un sitio fijo, lo marcan en el radar.
- **Encargos del día:** tres por personaje (uno largo, uno medio y uno corto, de tres vecinos
  distintos), los mismos todo el día; cambian a medianoche (`CITY_TIMEZONE`, por defecto
  `America/Bogota`). Cada uno tiene uno a tres pasos que se cumplen **en orden**, solo con lo hecho
  después de recibirlos; un hecho no cuenta para dos pasos. Algunos piden hacerlo de noche o con
  lluvia, otros se reinician si caduca un paquete. Se pagan solos al terminar ($60 a $260) y salen
  una tarjeta y, si no hay otra marca en el radar, el sitio del paso siguiente. Los de nivel 3 y 5
  son más exigentes.
- **Racha:** por cada día seguido con un encargo cobrado, +10 % en los encargos (hasta +50 %). Si
  faltas, baja a la mitad, no a cero.
- **Meta de la semana:** el trabajo de todos suma a una meta que rota (despensas, paquetes,
  pescado). Su objetivo se fija al empezar la semana según cuánta gente trabajó la anterior. Quien
  aportó lo mínimo cobra $200 una vez, desde el tablón, cuando se cumple.
- **Paga por jugar:** cada hora de juego **activo** (moverse más de 3 m entre guardados o trabajar
  aunque sea quieto) pagan $100 + $10 por nivel, hasta $250, y tres veces al día como máximo.
- **Tablón** (`/tablon` o **Y** mantenida → primera opción): nivel y barra de experiencia, racha, hora y clima,
  las tres tarjetas de encargos con su vecino (pulsar la cara marca el sitio), hasta tres propuestas
  con su motivo (la tienda que más comida necesita, reparto, pesca con lluvia, cajas) y la meta
  semanal con su botón de cobro. Con `/menus` sale una lista con lo mismo.
- **Avisos en pantalla:** tarjetas a la derecha (hasta tres, 5 s, entran deslizándose), la barra de
  experiencia con «Nivel N  +X» bajo el reloj del juego y el cambio de dinero junto a su contador.
- **Hora y clima:** un día del juego dura 2 horas reales, igual para todos; el clima cambia cada media
  hora (casi siempre despejado) y la lluvia o la niebla se avisan dos minutos antes. El backend usa
  la misma cuenta (los encargos de noche o de lluvia dependen de ella) y con lluvia pican más peces.
  Dentro de un interior la hora es fija. La hora se ve junto a la zona.

### Puertas y propiedades

El staff (rango 2) crea una puerta desde la calle con `/puerta`: nombre e interior. Se cruza con
**F** o tocando **Y**; con **Y** mantenida se compra, se cierra con llave, se dan copias, se vende (devuelve la mitad) o, si
eres staff, se le pone precio o se borra. Desde dentro siempre se puede salir.

### Mochila y tiendas

Con **N** se abre la mochila: usar, dar o tirar. Lo que está en el suelo se recoge con **Y** (dura
una hora). Toda puerta que lleve a un 24/7, pizzería, hamburguesería, bar o tienda de armas es una
tienda: se compra y vende desde dentro, en el icono del mostrador (donde no hay mostrador conocido,
tocando **Y**). Morir cuesta $100 de hospital.

En las **tiendas de ropa** cada conjunto se ve en 3D; lo comprado queda en tu armario y ponértelo de
nuevo es gratis.

### Vehículos

Se compran en el **concesionario** (hasta 2, uno de cada modelo). Todos los sitios salen en `/gps`.
Junto a tu vehículo, **Y** (toque) → cerrar o abrir, maletero, repostar (en una gasolinera), reparar (en el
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

- **Reparto:** pisa el icono de la central (junto al aeropuerto): hasta tres pedidos con tipo
  (normal, urgente, frágil, ruta de tres paradas según el nivel), destino, distancia y paga; quien es
  nuevo solo ve «Empezar». Te prestan una moto y marcan el destino; al llegar se entrega solo y la
  ruta pasa a la parada siguiente. Paga según la distancia.
- **Pesca:** con una caña (24/7), en el muelle, toca **Y** para lanzar. Cuando pique, **espacio**. El pescado
  se vende en los 24/7.

### Cadena de comida

Las tiendas se quedan sin comida. En el **almacén de alimentos** (`/gps`), pisa su icono (o toca **Y** para repetir) → preparar cajas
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
| `/tablon` | Nivel, encargos del día, meta de la semana y qué hacer ahora |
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
| `/reportar id motivo` | Avisar al staff (también apuntando a la persona y tocando **Y**) |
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

Los tests C++ se ejecutan al construir la imagen `game`:

```bash
docker build -f game-server/docker/Dockerfile -t rp-game .
```

Los del backend **crean y borran datos** (puertas, tiendas, personajes, hechos). **Nunca se ejecutan contra
la base de desarrollo** ni contra el entorno de `infra/`: se usa un Postgres desechable y un backend propio.
Desde la raíz del repo:

```bash
# 1. Postgres desechable (se borra al pararlo)
docker run -d --rm --name rp-test-pg -e POSTGRES_USER=rp_user -e POSTGRES_PASSWORD=ci \
  -e POSTGRES_DB=rp_db -p 127.0.0.1:55432:5432 postgres:16-alpine

# 2. Backend contra esa base (aplica las migraciones solo) y los tests
cd backend && npm ci && npm run build
export DATABASE_URL=postgresql://rp_user:ci@127.0.0.1:55432/rp_db \
       GRPC_SHARED_SECRET=ci-only-secret-0123456789 SEED_TEST_USER=true
node dist/main &            # espera a que escuche en 127.0.0.1:50051
node --test 'test/*.test.js'

# 3. Limpieza
kill %1 && docker stop rp-test-pg
```

Los tests parten de una base vacía: si el backend o `DATABASE_URL` apuntan a otra cosa (por ejemplo la
base de `infra/`), los resultados no valen y se ensucia esa base.
