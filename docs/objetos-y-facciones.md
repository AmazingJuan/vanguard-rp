# Objetos y facciones

Diseño aprobado el 2026-12-19. Primero los objetos, porque la armería de una facción tiene que guardar cosas reales.
Ideas tomadas de Optimus RP: lo que usas se ve en tu mano, el tamaño importa, cajas con unidades, cargadores aparte
y el barco de armas. Una pieza por sesión, en orden.

| | # | Pieza |
|---|---|---|
| [x] | 1 | Mano, tamaños, 10 huecos y clic para usar. Falta probarla en el juego |
| [x] | 2 | Cajas de armas y de munición: se abren con F y se cargan en brazos. Falta probarla en el juego |
| [x] | 3 | Armas y cargadores; cada arma con su número de serie; el anticheat aprende cuáles son legítimas. Falta probarla en el juego |
| [ ] | 4 | Almacenes con un solo sistema: maletero (absorbe la 5 del handoff), casa y armería |
| [ ] | 5 | Base de facciones: rangos y permisos como datos, armería con registro; después, el barco |

## Reglas

- **Mochila (N).** Un clic hace lo que diga el modo: Usar, Dar o Soltar. Al abrirla siempre está en Usar.
- **Usar.** Lo que se consume, se consume; lo demás va a la mano, y otro clic lo guarda. Una sola cosa en la mano.
- **Huecos.** 10 cosas distintas; las iguales se apilan. Todo el pescado ocupa uno: hay 30 clases y, si no, el
  muelle llenaría la mochila. Quien ya llevaba más de 10 lo conserva, pero no puede coger otra clase.
- **Tamaño** (`size` en `items.ts`). Por encima de `POCKET_SIZE` solo se lleva en las manos. Es el caso
  de las cajas, que además no ocupan hueco.
- **La mano** (`held_items`) marca algo de la mochila; si sale la última unidad, se vacía sola. Lo que se ve en la mano sale siempre de ahí: nada la pinta por su cuenta. Pescar equipa la caña,
  que se queda en la mano al terminar.
- **Armas (pieza 3).** Una corta y una larga como mucho. Se cambian con la rueda del ratón, que es lo propio del juego;
  la larga se ve en la espalda. Al morir cae solo la que se lleva desenfundada.
  - Catálogo en `weapons.rules.ts`: pistola, Desert Eagle, escopeta, MP5, AK-47 y M4, cada una con su cargador.
    Por ahora no se venden: las crea el staff de nivel 2 o más con `/armas`, a su mochila, y queda registrado.
  - Clic en el arma: la saca (y guarda lo que hubiera en la mano) u otra vez la guarda.
  - **Recarga:** el juego recibe las balas del arma más las de los cargadores de la mochila (`Weapon::bullets`) y recarga él
    solo. El contador sube o baja solo al conseguir o soltar cargadores. Cada cargador sale de la mochila al vaciarse el
    anterior: el juego lo cuenta (`Weapon::spend`) y el backend lo descuenta según `loads` (`saveRounds`). Por eso hay que
    guardar (`saver`) antes de mover también un cargador. Dos intentos previos, animación propia y sumar a media carga, quedaron mal.
    La tecla R no llega al servidor.
  - Las balas y el número de serie van con el arma: al darla, soltarla, meterla en el maletero o morir.
  - En el suelo, armas y cargadores duran 24 horas y lo demás una. No es infinito porque cada cosa es un texto
    flotante y el juego admite unos mil. El número de serie de un arma perdida sigue en la tabla `weapons`.
  - Al desconectarse, todo se queda con el personaje. Salir en pleno tiroteo para salvar el arma aún no se castiga.
  - El anticheat no detecta a quien congela sus balas en el cliente; sí armas ajenas y balas de más.
- **Cajas (pieza 2).** Una por clase: de un arma o de sus cargadores. Nombres y cantidades en `crates.rules.ts`.
  - En el suelo, F abre su ventana: sacar, meter y «Cargar en brazos». Sale primero la última arma que entró, con sus balas
    y su número de serie. Cualquiera que esté al lado puede abrirla.
  - En brazos no se dispara ni se conduce, y F la deja en el suelo; en una puerta, F entra con ella. Al subir a un vehículo,
    morir o desconectarse, cae al suelo. Si el servidor se cae, sigue en brazos al volver.
  - Las crea el staff con `/armas`, llenas o vacías, y queda registrado. Duran 24 horas desde el último uso; vacías, una.
  - Cajas y armas son objetos quietos (`LyingObjects`), visibles a 60 m; lo demás gira como pickup. La caja queda un paso
    delante de quien la deja, girada como esa persona, y no se puede dejar tapando una puerta. Son sólidas.
  - Aún no caben en el maletero: es parte de la pieza 4.

## Lo que SA-MP no permite

El aviso de clic no distingue el botón derecho y las teclas 1 a 0 no llegan al servidor. No volver a proponerlo.

## Handoff para la siguiente sesión

Escrito el 2026-12-19. Mensaje para empezarla:

> Lee `CLAUDE.md` y el handoff de `docs/objetos-y-facciones.md`. Pregúntame qué he visto de los pasos 1 a 3 y arregla lo
> que falle. Después enséñame el diseño del paso 4 (almacenes) y espera mi sí.

### Dónde estamos

- Rama `build-rapido`, con cuatro commits sin subir: rutas de trabajo y mochila, armas, arreglo del parpadeo y `CLAUDE.md`.
  Sin commit todavía: la pistola doble y las cajas.
- Piezas 1 (mano y mochila), 2 (cajas) y 3 (armas) hechas.
- Visto en el juego por el usuario: las armas, y le gustaron. Nada más está confirmado.

### Qué hay que hacer, en orden

**Paso 1. Pistola doble (akimbo): arreglo puesto, falta verlo en el juego.** `Weapons::restore` fija en 998 la habilidad de
pistola, recortada y Uzi. Que la causa fuera la habilidad al máximo es una hipótesis. Terminado cuando el usuario vea una sola
pistola al sacarla, tras morir y tras reconectar, y otro jugador también vea una.

**Paso 2. Confirmar en el juego lo ya hecho.** Lo hace el usuario; preguntarle qué ha visto y arreglar lo que falle.
- Suelo: con varias cosas juntas, recoger una no hace parpadear las demás, ni tampoco pasado un minuto.
- Armas: larga en la espalda (`Weapons::showBack`), iconos de los cargadores, balas iguales tras reconectar, y que
  al morir caiga solo la que estaba fuera.
- Mochila: que la caña y el pescado se vean bien en la mano (`Hand::draw`).
- Rutas de basura, autobús y camión, solo y en equipo. La lista completa está en `docs/beta.md`.

**Paso 3. Cajas: hechas, falta verlas en el juego.** Lo que solo se sabe mirando:
- Que la postura de cargar (`SpecialAction_Carry`) impida correr y se mantenga al cruzar puertas.
- En brazos se ve la sombra de la caja y no la del jugador. La dibuja el cliente; Optimus no hace nada
  con ella. Se pasó la caja del pecho a la mano derecha, como allí: ver si cambia y ajustar la posición en `Hand::draw`.
- Alturas de cajas y armas en el suelo: a ojo, en `domain/lying.hpp`.
- Que los golpes se corten al pulsar el clic (`Crates::holdStill`) y que al subir de copiloto bajen los brazos.
- Que la rueda no saque nada y que las armas vuelvan, con sus balas, al dejar la caja.

**Paso 4. Pieza 4: almacenes con un solo sistema.** Maletero, casa y armería con la misma ventana. Absorbe la pieza 5 de
`handoff-interacciones.md` (maletero en dos columnas): leerla antes. Diseño primero.

**Paso 5. Pieza 5: base de facciones.** Rangos y permisos como datos, armería con registro de quién saca qué (cada arma ya
tiene número de serie) y, al final, el barco de armas. El usuario las quiere muy realistas. Diseño primero.

**Después:** seguir con la pieza 4 de `handoff-interacciones.md` (gasolinera y taller sin bajarse) y las siguientes.

### Decisiones que faltan, sin prisa

- Cómo se consiguen armas aparte del staff, y a qué precio. Hoy solo `/armas`.
- Qué armas añadir. El catálogo es `backend/src/inventory/weapons.rules.ts`; con una entrada ahí y su cargador basta.
- Castigo por desconectarse en pleno tiroteo. Hoy el personaje conserva sus armas.
- Detectar a quien congela sus balas con un truco. El anticheat aún no lo ve.

### Antes de subir a producción

Fusionar con `main` ya no despliega: hay que hacerlo a mano. Antes: pasos 1 a 3 confirmados, y permiso explícito del usuario para subir y abrir el PR.
La base de producción recibirá las migraciones 026 a 030 (`backend/migrations/`): ya no se editan.

### Trampas aprendidas

- Todo lo que mueva un arma guarda antes sus balas (`Weapons::saver`) y después llama a `Weapons::sync`.
- Dar armas al cliente solo con `Weapons::restore`: fuera de ahí, el anticheat las quita y a la tercera expulsa.
- Con una caja en brazos el cliente no tiene armas (`Weapons::suspend`): `restore` lo respeta y sus balas no se cuentan.
- Una ventana repintada con las mismas piezas solo cambia lo distinto (`Panels::update`); con otras, la nueva se pinta antes
  de quitar la vieja. Lo que aparece y desaparece, pintarlo siempre, vacío o transparente.
- Una lista que sirve para varios clics lleva nombre (`Dialogs::list(..., stay)`): no se cierra al elegir.
- La postura de cargar no se quita sola: `Crates::lowerArms`. Al subir a un vehículo, solo cuando ya está sentado.
- Lo del suelo y los iconos se pinta con `Spots::set`, que solo toca lo que cambió. Borrar y recrear hace parpadear.
- Tests del backend con una base recién creada: repetirlos sobre la misma hace fallar «every balance matches the ledger»,
  porque otros tests cambian el dinero a mano.
