# Handoff: interacciones por arreglar

Auditoría hecha el 2026-12-19 **leyendo el código**, no jugando: lo que depende del cliente está marcado con «ver en
cliente». Aquí no hay nada implementado. Se hace **una pieza por sesión, en orden**, y se para al terminar cada una.

Mensaje para empezar una sesión:

> Lee `docs/handoff-interacciones.md` y haz solo la pieza N. Cumple «Reglas» y «Terminado cuando». Al acabar, marca
> la casilla, reinicia el servidor y dime qué debo probar en el juego.

## Estado

| | # | Pieza | Tamaño | Por qué en ese orden |
|---|---|---|---|---|
| [x] | 1 | Ventana del vehículo | grande | Lo más engorroso; las piezas 3, 4, 5 y 9 se apoyan en ella |
| [x] | 2 | Un fallo del backend no expulsa | pequeña | Es lo que te echaba al hablar con Chucho; aprobada y hecha, falta probarla en el juego |
| [x] | 3 | El trabajo en curso, al volante | pequeña | Hecha con las rutas de trabajo; falta probarla en el juego |
| [ ] | 4 | Gasolinera y taller sin bajarse | media | Se usan a diario |
| [ ] | 5 | Maletero en dos columnas | media | Se hará en la pieza 4 de `objetos-y-facciones.md` |
| [ ] | 6 | Cantidades en mochila y tiendas | media | Un clic por unidad; soltar no avisa |
| [ ] | 7 | Ventana de la persona | media | Dar algo obliga a elegir dos veces a quién |
| [ ] | 8 | Ventana de la puerta y «mis propiedades» | media | Comprar casa está escondido |
| [ ] | 9 | Concesionario y depósito | media | Se compra a ciegas |
| [ ] | 10 | GPS por categorías | pequeña | Una sola lista paginada |
| [–] | 11 | Almacén de comida | pequeña | Se quitó el almacén; volverá con la cadena de suministro |
| [ ] | 12 | Entrada: cancelar no expulsa | pequeña | Primer contacto de quien llega |
| [ ] | 13 | Acciones que solo existen como comando | pequeña | Repaso final |

## Qué falla, en resumen

Casi todo viene de cinco causas. Al arreglar una pieza, comprobar que no queda ninguna:

1. **Escondido.** Lo secundario (vehículo, puerta, reparto) solo sale en «Aquí», al pie de la Mochila.
2. **Solo a pie.** N no responde dentro de un vehículo (`features/inventory.hpp`, `onPlayerKeyStateChange`), así que
   al volante no hay GPS, ni tablón, ni vehículo, ni entrega.
3. **Listas sin datos.** Se abre una lista de verbos sin el estado de la cosa. Lo que no se puede hacer desaparece sin
   decir por qué, aunque el backend ya sabe el motivo.
4. **De uno en uno.** Maletero, mochila, tiendas y cajas mueven una unidad por clic y a veces reabren el menú.
5. **Salidas bruscas.** Un error o un «Cancelar» terminan en expulsión; soltar o abandonar no pregunta.

## Comparación con las GMs de referencia

Código en `~/Projects/gamemodes-referencia/`. **Se toman ideas, nunca código ni datos.**

| Acción | Nosotros | Ellas | Qué tomamos |
|---|---|---|---|
| Motor | Se enciende al subir; apagar es `/motor` | Optimus: disparo al volante. NGG y Super Roleplay: Y | Botón en la ventana |
| Luces, capó, maletero | No existe | Optimus: N al volante cambia las luces. NGG: una tecla abre una tabla «elemento / estado» (`vehicleauto.pwn:37`) | La tabla con estado, hecha ventana |
| Repostar | Bajarse, N, Aquí, lista, confirmar; solo lleno | AKRP: claxon junto al surtidor (`gameplay_callbacks.pwn:2465`). SC-RP: desde dentro, se para cuando quieras (`roleplay.pwn:31623`) | Claxon en el surtidor y cantidad a elegir |
| Reparar | Bajarse y la misma ruta | Dubai: claxon en el taller (`Dubai-V2.pwn:57751`) | Igual que repostar |
| Avería | Sin aviso antes de mirar el menú | Optimus: no arranca y explica que falla el motor (`optimusv3.pwn:39975`) | Decir siempre el motivo |
| Maletero | Lista; se reabre por unidad | Optimus: huecos numerados, también los vacíos (`:35040`). SC-RP: lista y luego sacar o guardar | Ver la capacidad; nosotros con rejilla |
| Llaves | No se ve quién tiene | Optimus: `/llaves` lista las tuyas (`:50851`) | La lista, en pantalla |
| Concesionario | Texto «nombre - precio» | gta-open: panel con modelo y precio (`dealership.inc:34`). Dubai: escaparate con modelo | Panel con modelo, depósito y consumo |
| Lo imposible | Desaparece | Medieval RP: el botón queda apagado (`trader-gui.pwn`) | Botón apagado **con el motivo** |
| Comprar y vender | Uno por clic | Medieval RP: fichas con el precio debajo | Ya tenemos la rejilla; falta la cantidad |

Ninguna resuelve todo: la mayoría depende de memorizar comandos (`/maletero ver`, `/refuel`, `/trunk`). Ahí no se
copia; nuestra regla de jugar con F y N es mejor. El objetivo es su **inmediatez** con nuestra **ventana**.

## Reglas

- Se juega con **F** (usar) y **N** (ventana). Ningún comando obligatorio. No volver a la tecla Y: no gustó.
- F no sirve junto a un vehículo: es la tecla de subirse. Por eso el vehículo va por N.
- Todo se usa en su punto marcado, con el radio único `kSpotRadius` (`domain/spot.hpp`).
- Los permisos, precios y motivos viven en el backend, con test. El juego solo los pinta.
- Toda ventana funciona también con `/menus` (versión sin cursor): cada dato y botón pasa por `canvas.row`.
- Medidas en `domain/layout.hpp`, con test en `tests/layout_test.cpp`. El cuerpo de una sección no debe pasar de
  `kBoardBody` (60 text draws). Las **seis pestañas ya están ocupadas** (`kTabsMax = 6`): no añadir otra.
- Textos: cortos, en español, sin tecnicismos. Precio en el propio botón.
- Se confirma solo lo que cuesta dinero o no tiene vuelta atrás.
- Los cambios de `.proto` solo añaden campos nuevos. Migraciones: archivo nuevo, nunca editar una aplicada.
- No hacer commit salvo que se pida. Hay mucho trabajo sin commit en la rama: no descartar nada.

Cada pieza del juego tiene un `.hpp` (qué ofrece) y un `.cpp` (cómo lo hace). Aquí se cita el `.hpp`; el código de
las funciones está en el `.cpp` del mismo nombre. Escribir las funciones en el `.cpp`: así tocar una solo compila ese
archivo (unos 15 s); tocar un `.hpp` compila también a quien lo incluye.

### Construir, probar y reiniciar

```bash
cd infra
docker compose build game      # compila y pasa los tests de C++; si fallan, no hay imagen
docker compose up -d --build   # aplica los cambios; desconecta a quien esté dentro
docker compose logs game | grep '\[rp\]'   # debe salir «pong from NestJS backend»
```

Los tests del backend (`npm test` en `backend/`) necesitan backend y Postgres **temporales**, nunca la base en uso:
`BACKEND_ADDRESS`, `GRPC_SHARED_SECRET` (largo; con uno corto no arrancó) y `DATABASE_URL`, ver `test/support.js`.
Última pasada, sin datos de prueba: 164 bien, 2 omitidos. Con `SEED_TEST_USER=true` falla «every balance matches the
ledger»; no se investigó, y no se sabe si ya fallaba antes.

Si el juego te desconecta: `docker compose logs game | grep kick` da el motivo.

---

## 1. Ventana del vehículo

**Hoy.** Bajarse, ponerse a menos de 4 m, N, Mochila, buscar «Este vehículo: X» en «Aquí», elegir en una lista y
confirmar. La lista solo lleva de título «Premier - 20/55 L». Ni daños, ni si está cerrado, ni llaves, ni por qué
falta «Repostar». Si es ajeno y está cerrado, solo un error en el chat. La pestaña «Vehículos» no deja hacer nada:
marca en el radar.

**Código.** `features/vehicle_menu.hpp` (`attach`, `open`, `choose`, `showMine`), `features/vehicles.hpp`
(`onPlayerStateChange`, `/motor`, `setEngine`), `features/inventory.hpp` (tecla N), `features/personal_window.hpp`,
`proto/vehicles/vehicles.proto`, `backend/src/vehicles/vehicle.rules.ts` y `vehicle.service.ts` (`describe`).

**Propuesta.** La sección «Vehículos» pasa a ser «Vehículo», dentro de la misma ventana de la N:

```
 Mochila | GPS | Tablón | VEHÍCULO | Dinero | Ayuda                    X
 +-----------+  Premier               Tuyo · Cerrado
 |  modelo   |  Gasolina  ######----  20 / 55 L
 | (su color)|  Estado    ########--  82 %
 +-----------+  Maletero  12 / 30     Llaves: Ana, Luis
 [Motor: no] [Luces: no] [Capó: no] [Abrir seguros]
 [Maletero]  [Repostar $105]  [Reparar $72]  [Dar llave]
   Lleva el vehículo a una gasolinera.
 [Marcar en GPS]  [Cambiar cerradura]  [Vender $2250]   [Mis vehículos >]
```

- **Al volante**, N abre directamente esta sección. Las demás pestañas quedan a un clic, también conduciendo.
- **A pie junto a un vehículo** (`Vehicles::nearest`), N abre aquí; la Mochila queda a un clic y `/inv` la abre siempre.
  Lejos de todo, N abre la Mochila como ahora.
- **Mis vehículos**: la rejilla actual. Tocar uno abre su ficha; desde lejos se ve el estado y «Marcar en GPS», con lo
  demás apagado («Acércate al vehículo»).
- Lo imposible se ve **apagado**; al tocarlo, su motivo sale en la línea de debajo. Nada desaparece.
- Ajeno y cerrado: misma ficha, solo con modelo, nombre y «Cerrado, no es tuyo». No revelar dueño, llaves ni maletero.
- Tras cada acción la ventana se **actualiza**, no se cierra.
- Quitar la opción «Este vehículo» de «Aquí». `/motor` se queda como atajo.

**Backend.** `DescribeVehicle` devuelve **todas** las acciones; `VehicleOption` gana `string denied = 3` (vacío = se
puede). `vehicleDenial` ya da esos motivos. La respuesta gana salud, coste de reparar, cerrado, propio,
ocupación y capacidad del maletero, y nombres de quienes tienen llave (solo si es tuyo). `UseVehicle` sigue
comprobando todo: un botón apagado no es seguridad.

**Juego.** Motor, luces y capó son del momento: `VehicleParams` (`engine`, `lights`, `bonnet`, `boot`), sin guardarse.
Solo conductor con llave. Cuidado con:
- `Vehicles::apply` reescribe parámetros; que no apague las luces ni cierre el capó.
- Un vehículo **cerrado expulsa a quien pase a conductor o pasajero**, dueño incluido (`onPlayerStateChange`). Cerrar
  desde dentro no debe echar a quien ya está, y cambiar de asiento tampoco.
- Juego y backend se despliegan juntos: el juego viejo mostraría las acciones denegadas como posibles.

**Terminado cuando**
- [ ] Al volante: N y un clic apagan el motor. A pie: N y un clic abren los seguros.
- [x] Cada acción apagada explica el motivo; test del backend por cada uno.
- [x] Un ajeno no recibe dueño, llaves ni maletero en la respuesta (test).
- [x] Funciona con `/menus`; tests de medidas y de presupuesto de la sección.
- [ ] Ver en cliente: que conducir con el cursor abierto sea aceptable y que ESC lo cierre. Si molesta, abrir solo
      por debajo de cierta velocidad.

Si no cabe en una sesión, cortar así: **1a** ficha a pie y al volante; **1b** «Mis vehículos» y lista de llaves.

## 2. Un fallo del backend no expulsa

**Hoy.** Cualquier excepción muestra «El servidor no está disponible» y expulsa (`features/player_tasks.hpp`, `run`).
Un error en una sola pantalla echa al jugador, como pasó con Chucho.

**Propuesta, aprobada el 2026-12-19.** Distinguir en `infrastructure/rpc.hpp:39`, que hoy lanza el mismo
`runtime_error` para todo:
- `UNAVAILABLE` o `DEADLINE_EXCEEDED`: el backend no está. Se mantiene lo actual.
- Cualquier otro: «Eso no funcionó. Ya quedó registrado.», se anota qué llamada fue y se sigue jugando.

Excepción: si falla **cargar o guardar el personaje**, se mantiene la expulsión, para no jugar sin guardar. Revisar
los `done` que dejan algo a medias (camión de reparto, pesca): al no llegar respuesta deben poder repetirse.

**Terminado cuando**
- [x] Test de C++ con los dos tipos de error.
- [ ] Un `throw` provocado en el tablón muestra el aviso y no desconecta; parar el backend sigue desconectando.
- [x] La telemetría sigue contando los errores (`takeErrors`).
- [x] Un autoguardado fallido también expulsa, con su motivo (antes solo se anotaba en el log).

## 3. El trabajo en curso, al volante

> Hecha de otra forma: el reparto y el cargamento se quitaron. Las rutas (`features/work.cpp`) ponen «Marcar» y
> «Dejar» en el Tablón, que se abre con N también al volante. Lo de abajo queda como historia.

**Hoy.** «Reparto: marcar la entrega» y «dejarlo» (`delivery.hpp:50`), y los del cargamento (`freight.hpp:37`), están en
«Aquí»: hay que bajarse del vehículo de reparto para volver a marcar el destino. «Dejarlo» no pregunta.

**Propuesta.** Una franja «Trabajo en curso» arriba del Tablón: qué llevas, a dónde, metros, pago, **Marcar** y
**Dejar** (con confirmación que diga qué se pierde). En la ficha del vehículo de trabajo, los mismos dos botones.
Quitar esas opciones de «Aquí» y corregir los textos que dicen «Pulsa N y marca la entrega otra vez».

Depende de la 1 (N al volante). Ojo: la sección Tablón ya es la más cargada (`kBoardBody`); con trabajo en curso la
franja sustituye a «Qué hacer ahora», no se suma.

**Terminado cuando**
- [ ] Se vuelve a marcar el destino sin bajarse, en reparto y en cargamento.
- [ ] Dejarlo pide confirmación; medidas y presupuesto con test.

## 4. Gasolinera y taller sin bajarse

**Hoy.** Sus puntos solo dicen «Con tu vehículo al lado: N» (`vehicle_menu.hpp`, `onTick`). Solo se llena entero
(`priceOf`, `REFUEL`): si no alcanza el dinero, no se reposta nada.

**Propuesta.** Con el vehículo en el punto, aviso «[Claxon] Repostar» o «[Claxon] Reparar». El claxon
(`Key::CROUCH` al volante) abre la ficha de la 1 en esa acción; a pie en el punto, **F** hace lo mismo con tu vehículo
más cercano. Repostar ofrece **$20 · $50 · Lleno**; si no te alcanza, «Lo que pueda pagar». Motor apagado mientras.

**Backend.** Cantidad en `UseVehicleRequest`. Cobra los litros que entran de verdad, en la misma transacción, sin pasar
del depósito; rechaza cero y negativos. Se conserva la comprobación del precio visto (`amount`).

**Cuidado.** `key_hints.hpp` y `interaction.hpp` solo trabajan a pie: hay que admitir al conductor **solo** en estos
puntos. Reparar llama a `restore` sobre el vehículo: ver en cliente que no saque ni mueva a quien va dentro.

**Terminado cuando**
- [ ] Repostar $20 sin bajarse: claxon y un clic.
- [ ] Tests: parcial, lleno, sin dinero, pasarse del depósito, cantidad inválida, libro de cuentas cuadrado.

## 5. Maletero en dos columnas

**Hoy.** Lista «Sacar: / Guardar:»; cada clic mueve **una** unidad y vuelve a abrir la lista (`trunk`).

**Propuesta.** Ventana con «Llevas» y «Maletero 12/30», ambas con las fichas de `item_grid.hpp`. Tocar una ficha la
elige; botones **1 · 5 · Todo**. Se actualiza en el sitio y abre la tapa de verdad (`boot`) mientras está abierta. Se
cierra si el vehículo se mueve o te alejas.

**Backend.** `int32 quantity` en `MoveTrunkRequest` (0 = 1). Todo o nada; respeta la capacidad del maletero (la
mochila hoy no tiene límite). Dos personas sacando a la vez no duplican nada: test de concurrencia.

**Cuidado.** `itemGrid` pinta 8 fichas de 5 text draws. Dos rejillas completas son 80 y se pasan del límite: usar 2x2 o
2x3 por lado, con página, y comprobar el presupuesto.

**Terminado cuando**
- [ ] Guardar 10 objetos iguales son 3 clics o menos, sin que la ventana parpadee ni se cierre.

## 6. Cantidades en mochila y tiendas

**Hoy.** Usar, dar, soltar, comprar y vender van de uno en uno (`inventory.hpp`). Soltar no avisa.

**Propuesta.** El mismo selector **1 · 5 · Todo** de la 5, en un solo sitio reutilizable. En tiendas, el botón lleva el
total («Comprar 5 · $60»). Soltar **una** unidad no pregunta; soltar varias, sí.
Con la 1 y la 3 hechas, «Aquí» queda casi vacío: si ya no tiene opciones, quitarlo y dar ese espacio a la rejilla.

**Backend.** Cantidad en las peticiones de inventario, en una transacción. Comprobar existencias de la tienda, dinero,
hueco y efecto en la comida que se agota (`supply`).

**Terminado cuando**
- [ ] Comprar 5 es elegir, cantidad y comprar. Tests de límites y de que el total cobrado es el mostrado.

## 7. Ventana de la persona

**Hoy.** F junto a alguien abre una lista de verbos (`interaction.hpp`, `openPerson`). Desde la Mochila, «Dar» vuelve a
preguntar a quién. Se da una unidad. El dinero se escribe a mano. Quien recibe no decide nada.

**Propuesta.** Ventana con su modelo, nombre y lo que sabes de esa persona, y botones: **Dar dinero** ($20 · $50 · $100 ·
Otra), **Dar objeto** (tu rejilla, con cantidad), **Dar llave** (casa o vehículo, elegida ahí), **Reportar**. El
destinatario ya está elegido. Si al abrir «Dar» desde la Mochila solo hay una persona al lado, ir directo a ella.

Quien recibe objetos o llaves ve un aviso «X te da 3 refrescos» con **Aceptar / No**, que caduca a los 15 s. El dinero no
lo necesita. La oferta la guarda el juego; el backend mueve las cosas solo al aceptar y vuelve a comprobar distancia y
existencias. El aviso no debe abrir ventana encima si la persona conduce, pesca o escribe.

El intercambio con las dos partes a la vez (objeto por dinero) es otra función: no entra aquí.

**Terminado cuando**
- [ ] Dar $50: F y dos clics. Nadie recibe un objeto sin aceptarlo.
- [ ] Tests: caducar, alejarse, desconectarse y gastar el objeto antes de que acepten.

## 8. Ventana de la puerta y «mis propiedades»

**Hoy.** «Esta puerta» está en «Aquí» (`doors.hpp:55`). Comprar solo aparece cuando falla al entrar. No se ve quién tiene
llave ni hay lista de tus propiedades.

**Propuesta.**
- Puerta **en venta**: F abre la ficha (nombre, tipo, precio, **Comprar**, **Entrar a ver** si hoy se permite entrar).
- Puerta **tuya**: F entra, como ahora. N junto a ella abre su ficha: cerrar, dar llave, cambiar cerradura, precio.
- Igual que en la 1: todo visible, lo imposible apagado y con motivo (`DescribeDoor` con `denied`).
- «Mis propiedades»: en la sección Dinero, con Marcar en GPS. No hay sitio para otra pestaña.
- Si hay puerta y vehículo a la vez, gana lo más cercano.

**Terminado cuando**
- [ ] Alguien nuevo compra una casa sin que se le explique cómo.
- [ ] Ver quién tiene llave solo lo puede el dueño (test).

## 9. Concesionario y depósito

**Hoy.** Lista de texto sin modelo, depósito ni consumo, aunque el backend los tiene (`MODELS`: `tank`, `perKm`). El
depósito lista **todos** tus vehículos, también los que no están allí.

**Propuesta.** Concesionario: rejilla con modelo y precio; al elegir, ficha con depósito, autonomía (`tank / perKm`),
maletero, plazas y **Comprar $4500**. Apagado con motivo si no alcanza o ya tienes 2. Colores: elegir entre 6 antes de
pagar. Depósito municipal: solo los `impounded`, con su tarifa en el botón; si no hay, decirlo y decir dónde están los
tuyos. Probar un vehículo antes de comprar no entra aquí.

**Backend.** Añadir `tank` y `per_km` a `Model`, y el color a `BuyVehicle`, validado contra la lista.

**Terminado cuando**
- [ ] Se compara y se compra sin salir de la ventana. El depósito no enseña vehículos que no están allí.
- [ ] Antes de listar solo los `impounded`, comprobar si alguien usa hoy la grúa para traer uno lejano: es un cambio de regla.

## 10. GPS por categorías

**Hoy.** Todo en una rejilla por distancia, de 8 en 8 (`gps.hpp`, `showPlaces`).

**Propuesta.** Fila de filtros: **Cerca · Trabajo · Tiendas · Vehículo · Mío**. `Place` gana una categoría que pone quien lo
registra. «Cerca» es lo actual. Recordar el último filtro durante la sesión. Sin buscador: con filtros no hace falta.

**Terminado cuando**
- [ ] La gasolinera más cercana: N, GPS, Vehículo y primer sitio. También al volante.
- [ ] Cada sitio tiene categoría (test) y el presupuesto de la sección sigue bien.

## 11. Almacén de comida

> Aparcada: ya no hay almacén ni cajas. Lo de abajo queda como historia.

**Hoy.** Lista de dos verbos que se reabre tras cada caja (`freight.hpp`, `openWarehouse`); la central de reparto, al
lado, ya tiene ventana propia.

**Propuesta.** Ventana como la de la central: existencias, cajas que llevas, pago por caja, qué tienda necesita más,
**Preparar caja** y **Llevar a una tienda**. Preparar varias seguidas sin reabrir. Hacerla junto con B3 de
`docs/diseno.md`: `SkillBar` al empacar y estado de la carga.

**Terminado cuando**
- [ ] Cinco cajas seguidas sin volver a abrir el menú. `/caja` deja de hacer falta.

## 12. Entrada: cancelar no expulsa

**Hoy.** ESC en cualquier diálogo de entrada expulsa al instante y sin mensaje (`entry_flow.hpp:77`).

**Propuesta.** En la contraseña, preguntar «¿Salir del servidor?» (Salir / Volver). En el nombre del personaje, volver a la
lista. La lista, al cancelar, hace la misma pregunta. Sigue valiendo el tiempo máximo para entrar, si lo hay;
comprobarlo, porque quedarse en el diálogo no debe ocupar una plaza para siempre.

**Terminado cuando**
- [ ] ESC por error nunca echa a nadie, y salir muestra un mensaje.

## 13. Acciones que solo existen como comando

**Hoy.** `/motor`, `/caja`, `/pagar`, `/me`, `/do`, `/b`, `/g`, `/s`, `/guia`, `/menus`, `/duda`, `/dudas`, `/bug`, `/reglas`.

**Propuesta.** Tras la 1, la 7 y la 11, los tres primeros ya tienen botón. En **Ayuda**, convertir el texto en botones:
Preguntar a todos, Reportar un fallo, Reglas, Guía y Menús sin cursor. El chat de rol sigue por comando: escribir es su
forma natural y quien viene de otro servidor ya los conoce.
Staff (`/reportes`, `/tp`, `/puerta`): pocas personas y con práctica; no tocar ahora.

**Terminado cuando**
- [ ] Cada comando de jugador, salvo los de chat, tiene un botón equivalente.

---

## Medida de éxito

Pulsaciones y clics contados sobre el código; confirmar en el juego.

| Acción | Hoy | Objetivo |
|---|---|---|
| Apagar el motor | escribir `/motor` | 2 |
| Cerrar el vehículo, al lado | 3 (N, «Este vehículo», Cerrar) | 2 |
| Repostar, llegando conduciendo | 5 (bajarse, N, «Este vehículo», Repostar, Sí) | 2 |
| Volver a marcar la entrega, conduciendo | 3 y volver a subir (bajarse, N, marcar) | 3 sin bajarse |
| Guardar 10 objetos iguales | unas 13 (3 para abrir y 1 por unidad) | 5, contando abrir |

Cada pieza termina con una prueba en el juego. Si algo no gusta, se corrige **antes** de pasar a la siguiente.
