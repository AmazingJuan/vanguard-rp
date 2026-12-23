# Vanguard RP — Reglas de trabajo para Claude

Servidor de roleplay para **SA-MP / open.mp** (C++20 en `game-server/`, NestJS gRPC en `backend/`, contratos en `proto/`, Docker Compose en `infra/`).

Responde siempre en **español**. Todo texto visible al jugador va en español, corto y sin tecnicismos.

---

## 1. Reglas de flujo de trabajo (obligatorias)

1. **Diseña y confirma antes de codear cambios de UX/interacción.**
   - Si una tarea cambia menús, teclas, flujos de usuario o añade una pantalla nueva, **presenta primero el diseño en texto/ASCII (10–15 líneas)** y espera el "sí" explícito del usuario antes de editar código o lanzar subagentes.
   - Nunca reescribas un sistema de interacción por tu cuenta sin aprobación previa.
2. **Una pieza por sesión, commits pequeños y sin `Co-Authored-By`.**
   - Sigue el orden de `docs/handoff-interacciones.md` (una pieza a la vez).
   - No hagas `git commit` ni `git push` salvo que el usuario lo pida.
   - Cuando hagas commits: pequeños, enfocados y **nunca** añadas `Co-Authored-By: Claude`.
   - No dejes ramas mergeadas acumulándose; limpia la rama local/remota tras fusionar un PR.
3. **Cuándo usar Opus directo vs. subagentes Sonnet:**
   - **Opus directo (sin subagente):** piezas pequeñas y medianas, diseño de UX/interacción, depuración de bugs y revisiones. Evita el "teléfono descompuesto" y el doble coste de re-leer todo.
   - **Subagente Sonnet:** solo para trabajo mecánico y 100% especificado (replicar un patrón existente, boilerplate, añadir tests). Si lanzas un subagente, incluye en el prompt las rutas exactas, invariantes y trampas relevantes de este archivo.
4. **Honestidad sobre pruebas en el cliente.**
   - En esta máquina **no hay cliente GTA SA / open.mp**. Que compile y pasen los tests unitarios **no** prueba que se vea o funcione bien en el juego.
   - Al terminar una pieza, indica explícitamente qué verificaste (compilación/tests) y dale al usuario una **lista corta de 3–5 pasos concretos para probar en el cliente**. Si reporta un fallo visual o de clics, pídele captura o revisa `docker compose logs game`.

---

## 2. Arquitectura y límites de plataforma

- **SA-MP / open.mp únicamente — cero código en el cliente.** No propongas ni busques mecánicas de FiveM o MTA (ojo de FiveM, menús web/CEF, clic derecho en objetos).
- **Referencia principal de diseño:** Optimus Roleplay V3 (`../gamemodes-referencia/lleps_Optimus-Roleplay-V3`). Se toman **ideas de UX**, nunca código ni datos literales.
- **Separación de responsabilidades:**
  - `backend/` (NestJS + PostgreSQL): dueño de todas las reglas de negocio, permisos, precios, validaciones y motivos de rechazo.
  - `game-server/` (C++20, 32 bits): solo pinta, recoge entradas y ejecuta lo que el backend autoriza.
- **Compilación rápida (~15 s):**
  - Cada feature/infraestructura tiene `.hpp` (declaraciones) y `.cpp` (implementación).
  - Escribe lógica nueva en el `.cpp`, no inline en el `.hpp` (editar un `.hpp` recompila a todos sus consumidores).
- **Contratos y migraciones:**
  - `proto/`: solo añadir campos nuevos (compatibilidad hacia atrás).
  - `backend/migrations/`: siempre archivo nuevo; **nunca** editar una migración ya aplicada.

---

## 3. Reglas innegociables de UX

- **Solo dos teclas de interacción:** `F` (actuar en el mundo) y `N` (ventana personal/vehículo).
  - **Nunca volver a la tecla `Y`** ni a menús de "mantener presionada una tecla".
  - `F` no se usa junto a un vehículo (es la tecla nativa de subirse); el vehículo se gestiona con `N`.
  - Ninguna acción común debe exigir memorizar comandos.
- **Puntos de interacción uniformes:** todo lo que se usa a pie (mostradores, puertas, central, almacén, objetos del suelo) usa el radio único `kSpotRadius` (`game-server/src/domain/spot.hpp`, 1.8 m). Todas las tiendas/comercios interactúan en su mostrador, nunca en cualquier punto del interior.
- **Ventana `N` y presupuesto de pantalla (`game-server/src/domain/layout.hpp`):**
  - Lienzo SA-MP: `640 × 448`. Nunca tapar `kChat`, `kNativeHud` ni `kRadar`.
  - Las **6 pestañas ya están ocupadas** (`kTabsMax = 6`): no añadir una séptima.
  - El cuerpo de una sección no debe superar `kBoardBody` (60 TextDraws).
  - Todas las medidas se definen en `domain/layout.hpp` y se validan en `tests/layout_test.cpp`.
- **Compatibilidad `/menus`:** toda ventana gráfica debe seguir funcionando en modo clásico sin cursor (`/menus`), pasando datos y botones por `canvas.row`.
- **Feedback claro:** los botones no disponibles se muestran deshabilitados **con el motivo** (nunca desaparecen en silencio). Solo se pide confirmación para gastar dinero o acciones irreversibles.
- **Privacidad en objetos ajenos:** al mostrar un vehículo o propiedad ajena, no filtrar datos privados (gasolina, daños, precios calculados a partir de esos datos).

---

## 4. Checklist de trampas de open.mp / SA-MP (errores ya ocurridos)

Comprueba esto antes de dar cualquier cambio por terminado:

- **Preview de vehículos (`draw::model`):** pasar siempre el color explícito (`setPreviewVehicleColour(colour, colour)`). Si se omite, el cliente elige un color aleatorio en cada redibujado.
- **TextDraws clickeables:** usar `draw::box(..., /*clickable=*/true)` (`LD_SPAC:white` + `setTextSize({w, h})`). No hagas clickeables TextDraws de texto crudo sin caja/área explícita, y respeta el alineamiento (`draw::text` ajusta `textSize` distinto para `Center`, `Right` y `Left`).
- **Codificación de texto:** todo texto en TextDraws debe pasar por `draw::screenText` (`rp::domain::plainText`) para convertir UTF-8 a texto válido de SA-MP preservando `~n~`.
- **Diálogos y estado:** nunca lleves un booleano paralelo para saber si hay un diálogo abierto; consulta el estado real del servidor/jugador para que un diálogo pisado (p. ej. `/menus`) no bloquee teclas hasta reconectar.
- **Muerte / reaparición (`onPlayerRequestClass`):** no apiles parches a ciegas; consulta los headers del SDK en `game-server/sdk/include/` antes de asumir el ciclo de vida de spawn de open.mp.
- **Cuentas de prueba y seeder (`backend/src/infrastructure/test-user.seeder.ts`):**
  - Al depurar fallos reportados por el usuario, reproduce el **estado real de `Prueba` (`Carlos_Prueba`) y `Prueba2`**, no solo cuentas nuevas en una DB vacía (un estado pre-sembrado ya causó el bug de Chucho).
  - No dejes objetos permanentes tirados en el suelo desde el seeder.
- **Expulsiones silenciosas:** revisa siempre `docker compose logs game | grep kick` si el jugador reporta que se cierra la conexión.

---

## 5. Comandos de build, tests y reinicio

```bash
# Compilar juego y ejecutar tests C++ (si fallan los tests, no se genera imagen)
cd infra && docker compose build game

# Aplicar cambios locales (desconecta a jugadores activos; no hace falta preguntar ni esperar)
cd infra && docker compose up -d --build
docker compose logs game | grep '\[rp\]'   # debe mostrar "pong from NestJS backend"
docker compose logs game | grep kick       # diagnóstico si el servidor expulsa a un jugador
```

- **Tests del backend (`npm test` en `backend/`):** ejecutar siempre contra un Postgres y backend **temporales**, nunca contra el volumen de la base en uso (`DATABASE_URL`, `BACKEND_ADDRESS`, `GRPC_SHARED_SECRET` largo; ver `backend/test/support.js`).
- **Nota de CI / deploy:** proyecto en pausa, sin despliegue automático; los merges a `main` solo compilan, prueban y publican imágenes (`AIRPORT_TEST` y cuentas de prueba siguen activos durante la beta; ver `docs/produccion.md`).
