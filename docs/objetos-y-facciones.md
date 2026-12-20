# Objetos y facciones

Diseño aprobado el 2026-12-19. Primero los objetos, porque la armería de una facción tiene que guardar cosas reales.
Ideas tomadas de Optimus RP: lo que usas se ve en tu mano, el tamaño importa, cajas con unidades, cargadores aparte
y el barco de armas. Una pieza por sesión, en orden.

| | # | Pieza |
|---|---|---|
| [x] | 1 | Mano, tamaños, 10 huecos y clic para usar. Falta probarla en el juego |
| [ ] | 2 | Cajas: se abren con F, se sacan y meten unidades, se cargan a dos manos |
| [ ] | 3 | Armas y cargadores; cada arma con su número de serie; el anticheat aprende cuáles son legítimas |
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
- **Caja en brazos (pieza 2).** No se dispara, corre ni conduce; F la deja en el suelo.

## Lo que SA-MP no permite

El aviso de clic no distingue el botón derecho y las teclas 1 a 0 no llegan al servidor. No volver a proponerlo.
