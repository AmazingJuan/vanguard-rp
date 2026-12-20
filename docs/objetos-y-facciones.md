# Objetos y facciones

Diseño aprobado el 2026-12-19. Primero los objetos, porque la armería de una facción tiene que guardar cosas reales.
Ideas tomadas de Optimus RP: lo que usas se ve en tu mano, el tamaño importa, cajas con unidades, cargadores aparte
y el barco de armas. Una pieza por sesión, en orden.

| | # | Pieza |
|---|---|---|
| [x] | 1 | Mano, tamaños, 10 huecos y clic para usar. Falta probarla en el juego |
| [ ] | 2 | Cajas: se abren con F, se sacan y meten unidades, se cargan a dos manos |
| [x] | 3 | Armas y cargadores; cada arma con su número de serie; el anticheat aprende cuáles son legítimas. Falta probarla en el juego |
| [ ] | 4 | Almacenes con un solo sistema: maletero (absorbe la 5 del handoff), casa y armería |
| [ ] | 5 | Base de facciones: rangos y permisos como datos, armería con registro; después, el barco |

## Reglas

- **Mochila (N).** Un clic hace lo que diga el modo: Usar, Dar o Soltar. Al abrirla siempre está en Usar.
- **Usar.** Lo que se consume, se consume; lo demás va a la mano, y otro clic lo guarda. Una sola cosa en la mano.
- **Huecos.** 10 cosas distintas; las iguales se apilan. Todo el pescado ocupa uno: hay 30 clases y, si no, el
  muelle llenaría la mochila. Quien ya llevaba más de 10 lo conserva, pero no puede coger otra clase.
- **Tamaño** (`size` en `items.ts`). Por encima de `POCKET_SIZE` solo se lleva en las manos. Aún no hay nada tan
  grande en el catálogo: las cajas serán lo primero.
- **La mano** (`held_items`) marca algo de la mochila; si sale la última unidad, se vacía sola. Lo que se ve en la mano sale siempre de ahí: nada la pinta por su cuenta. Pescar equipa la caña,
  que se queda en la mano al terminar.
- **Armas (pieza 3).** Una corta y una larga como mucho. Se cambian con la rueda del ratón, que es lo propio del juego;
  la larga se ve en la espalda. Al morir cae solo la que se lleva desenfundada.
  - Catálogo en `weapons.rules.ts`: pistola, Desert Eagle, escopeta, MP5, AK-47 y M4, cada una con su cargador.
    Por ahora no se venden: las crea el staff de nivel 2 o más con `/armas`, a su mochila, y queda registrado.
  - Clic en el arma: la saca (y guarda lo que hubiera en la mano) u otra vez la guarda. Vacía, se carga sola si hay
    cargador. Clic en un cargador: suma sus balas al arma, hasta tres cargadores dentro; no se pierde ninguna.
  - Las balas y el número de serie van con el arma: al darla, soltarla, meterla en el maletero o morir.
  - En el suelo, armas y cargadores duran 24 horas y lo demás una. No es infinito porque cada cosa es un texto
    flotante y el juego admite unos mil. El número de serie de un arma perdida sigue en la tabla `weapons`.
  - Al desconectarse, todo se queda con el personaje. Salir en pleno tiroteo para salvar el arma aún no se castiga.
  - El anticheat no detecta a quien congela sus balas en el cliente; sí armas ajenas y balas de más.
- **Caja en brazos (pieza 2).** No se dispara, corre ni conduce; F la deja en el suelo.

## Lo que SA-MP no permite

El aviso de clic no distingue el botón derecho y las teclas 1 a 0 no llegan al servidor. No volver a proponerlo.

## Handoff para la siguiente sesión (2026-12-19)

Mensaje para empezarla:

> Lee `CLAUDE.md` y `docs/objetos-y-facciones.md`. Arregla el fallo de la pistola doble y después haz la pieza 2,
> cajas: enséñame primero el diseño y espera mi sí.

**Estado.** Piezas 1 y 3 hechas, en commits de la rama `build-rapido` junto con las rutas de trabajo; sin subir. El usuario ya
usó las armas en el juego y le gustaron. Del resto de la lista de `beta.md` no ha dicho nada: preguntarle.

**1. Fallo por arreglar: la pistola sale doble (akimbo).**
- Causa probable, leída en el código y sin probar: GTA SA da dos pistolas a quien tiene la habilidad del arma al máximo (999),
  y nadie la fija: `setSkillLevel` no se llama en ningún sitio, así que vale lo que traiga el servidor por defecto.
- Arreglo: fijar `PlayerWeaponSkill_Pistol` por debajo de 999 (p. ej. 998). Hacer lo mismo con `SawnOff` y `Uzi`, que
  también se duplican, aunque aún no estén en el catálogo.
- Sitio: `Weapons::restore` (`game-server/src/features/weapons.cpp`), antes de dar las armas; corre al recibirlas y al
  reaparecer. Comprobar en el SDK si la habilidad se pierde al reaparecer.
- Terminado cuando: en el cliente sale una sola pistola al sacarla, tras morir y tras reconectar, y otro jugador también ve una.

**2. Pieza 2: cajas.** Lo aprobado está en la tabla y en «Reglas». Falta el diseño de la interacción, que se confirma antes
de escribir código. Lo que ya existe y sirve:
- `size` mayor que `POCKET_SIZE` (`items.ts`) obliga a llevarlo en las manos; `pockets.ts` ya lo respeta.
- Una caja tiene contenido propio, como un arma tiene balas: seguir el patrón de `weapons` (clave con número y tabla aparte).
- Con una caja en brazos no se dispara: `Weapons` deja sacar el arma con la rueda, habrá que impedirlo.

**Trampas aprendidas.**
- Todo lo que mueva un arma guarda antes sus balas (`Weapons::saver`) y después llama a `Weapons::sync`.
- Dar armas al cliente solo con `Weapons::restore`: fuera de ahí, el anticheat las quita y a la tercera expulsa.
- Lo que hay en el suelo y los iconos se pintan con `Spots::set`, que solo toca lo que cambió. No borrar y recrear: parpadea.
- Tests del backend con una base recién creada: al repetirlos sobre la misma, falla «every balance matches the ledger»
  porque otros tests cambian el dinero a mano.
