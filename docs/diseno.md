# Diseño del juego

Qué sistemas tiene la ciudad, por qué, de qué gamemode sale cada idea y en qué orden se hacen.
Las referencias están clonadas en `../gamemodes-referencia/` (fuera de este repositorio).

## La idea
**Una sola ciudad donde todo toca a todo.** Las gamemodes famosas acumulan decenas de sistemas
sueltos. Aquí un sistema solo entra si produce algo que otro consume:

```
 trabajos ──► mercancía ──► tiendas y negocios ──► clientes
    │             │                  │
    │             └─ robo ─► mercado negro ─► bandas ─► barrios
    │                  │                                  │
    └─ impuestos ─► caja de la ciudad ─► policía y médicos ◄┘
```

Ejemplo: alguien roba un camión de comida → la tienda se queda sin existencias → el tablón ofrece un
transporte mejor pagado → la policía recibe el aviso → el barrio empeora → sube el riesgo y la paga.

### Reglas para aceptar un sistema
1. Usa al menos uno de los motores comunes (abajo); no trae su propia versión.
2. Se juega con **F** (y **N** para tu menú), sin memorizar comandos. El comando es solo un atajo.
3. Funciona con una persona conectada y mejora con diez.
4. Las reglas viven en el backend, con prueba. El dinero pasa por el libro contable.
5. Nada que dé ventaja se compra con dinero real.

## Motores comunes
Cuatro piezas que comparten todos los sistemas.

| Motor | Qué es | Lo usan | Inspiración |
|---|---|---|---|
| **Hechos** | Cada acción terminada deja una fila («entregó un paquete», «vendió pescado») en la misma transacción que la pagó | misiones, niveles, tablón, logros, barrios, antecedentes | `krustowski_crazy-race-life-2/src/modules/quest.pwn` (`QuestEvent`) |
| **Encargos** | Recoger, llevar y cobrar, con plazo, pago fijado al empezar y tiempo mínimo creíble | reparto, transporte, taxi, basura, contratos entre jugadores | `DignitySAMP_medieval-roleplay/gamemodes/modules/world/orders/orders.pwn`, `Open-GTO_Open-GTO/sources/missions/trucker.pwn` |
| **Organizaciones** | Miembros, rangos con permisos, caja y almacén. Un solo sistema para todas | policía, médicos, negocios, bandas | `DignitySAMP_medieval-roleplay/gamemodes/modules/groups/groups.pwn`, `OpenRoleplay_OpenRP.Framework/src/OpenRP.Framework/Features/Factions` |
| **Destreza** | Un minijuego corto con una única interfaz; lo que cambia es la dificultad | pesca, basura, mecánica, minería, forzar cerraduras | `PatrickGTR_gta-open/gamemodes/core/systems/mini-games/keymash/keymash.inc`, `.../user-interface/ui_minigame.inc` |

## Orden de construcción
Cada ola termina en algo jugable. No se empieza una sin haber probado la anterior en el juego.

### Ola 1 · Siempre hay algo que hacer (#36, #21, #57)
Lo que más se nota con poca gente, y la base (hechos) de todo lo demás.

| Pieza | Decisión | Referencia |
|---|---|---|
| 1.1 Hechos | Tabla `facts`, escrita por los trabajos y ventas que ya existen | CRL2 `quest.pwn` |
| 1.2 Nivel del personaje | Experiencia por hecho; el nivel abre encargos, nunca da poder en combate | `Open-GTO_Open-GTO/sources/player/player_level.pwn` |
| 1.3 Misiones del día | Tres por personaje y día, hechas con lo que ya se puede hacer | CRL2 `quest.pwn`; tareas diarias de Medieval |
| 1.4 Paga por jugar | Cada hora **activa**, con tope diario | `neetoons_samp-super-roleplay/gamemodes/core/playerPayDay.inc` |
| 1.5 Tablón | «¿Qué hago ahora?»: misiones, tienda con menos comida, trabajos; elegir marca el GPS | tablones y «Suggested» de `DignitySAMP_medieval-roleplay/full-overview.md` |
| 1.6 Teclas en pantalla | Cerca de algo aparece «F  Entrar a Casa» | `Southclaws_ScavengeSurvive/gamemodes/sss/core/ui/key-actions.pwn` |
| 1.7 Hora y clima | Día de 2 horas reales; el clima se calcula, no se sortea, así que se puede anunciar | `OpenRP.Framework/Features/WorldWeather`, `WorldTime` |

### Ola 2 · Oficios que se necesitan (#32, #33, #35)
| Pieza | Decisión | Referencia |
|---|---|---|
| Destreza | Se extrae de la pesca actual y se comparte | gta-open `keymash.inc` |
| Taxi | Pasajeros NPC si no hay clientes reales; taxímetro y valoración de 1 a 5 | CRL2 `taxi.pwn`; SRP `sub_modules/taximeter.inc`; `W-Codyz_KHUPHO5_OMP/gamemodes/modules/job/taxi/taxi_rating.inc` |
| Basurero | Los contenedores se llenan solos; lo reciclado da material | gta-open `systems/jobs/garbage_collector.inc` |
| Minería y tala | Dan material: lo piden el taller y, más adelante, los muebles | `fghouri_sf-cnr/.../features/minijobs/mining.pwn`, `lumberjack.pwn` |
| Mecánico | Repara en la calle gastando material; el taller sigue siendo la opción cara y siempre abierta | `eakwarp_valakas-trucker/systems/repair.inc` |
| Convoy | Los camiones que viajan juntos cobran más | valakas `systems/convoy.inc` |
| Precio según oferta | Lo que todos venden baja; lo que falta sube, entre ×0,6 y ×1,5 | propia |

### Ola 3 · La ciudad funciona (#24, #34, #26, #23)
| Pieza | Decisión | Referencia |
|---|---|---|
| Organizaciones | El motor común, primero con negocios: empleados, caja y existencias | Medieval `groups.pwn`; CNR `features/business/business.pwn` |
| Caja de la ciudad | Un impuesto pequeño a las ventas paga a policía y médicos; si está vacía, se nota | recompensas pagadas por el condado en Medieval |
| Banco y cajeros | Ingresar, sacar y transferir; lo del banco no se puede robar | `OpenRP.Framework/Features/Banking` |
| Teléfono | Contactos, mensajes, llamadas y anuncios en una ventana | `OpenRP.Framework/Features/Phones` |
| Contratos | Una persona encarga, el dinero queda retenido y otra cumple | «Contracts» de Medieval |
| Licencia de conducir | Examen práctico corto | `OpenRP.Framework/Features/Jurisdictions` como guía de normas |

### Ola 4 · Consecuencias (#25, #39, #40, #58)
Se hace entera: robo sin policía, o policía sin médicos, rompe el equilibrio.

| Pieza | Decisión | Referencia |
|---|---|---|
| Heridas | Al llegar a cero caes herido: esperas ayuda, te arrastras o te rindes | SRP `sub_modules/injured.inc` |
| Médicos | Si no hay ninguno conectado atiende un NPC, más caro y lento | enfermería de Medieval; CNR `minijobs/paramedic.pwn` |
| 911 | Formulario corto; el aviso llega a quien está de servicio | `OpenRP.Framework/Features/EmergencyCalls` |
| Policía | Búsqueda por hechos **presenciados**, multa, esposas y arresto | CNR `features/cop/arrest.pwn`, `ticket.pwn` |
| Robo a tiendas | Se roba la caja real de la tienda; mínimo de policías y espera por tienda (30 min) y por grupo (5 min) | SRP `sub_modules/robbery.inc`; CNR `robbery/safes.pwn` |
| Cárcel | Trabajar acorta la condena; fianza | CNR `cop/jail.pwn`, `bail.pwn` |
| Salir en pelea | El personaje cuenta como herido | #58 |
| Incendios | Evento de ciudad para quien esté cerca | CNR `features/fires.pwn` |

### Ola 5 · Barrios y bandas (#38, #24, #45)
| Pieza | Decisión | Referencia |
|---|---|---|
| Barrios | Unos 12, no cien. Mejoran o decaen según los hechos ocurridos en ellos | propia |
| Bandas | Organizaciones con influencia, ganada con actividad y no solo a tiros | `neetoons_samp-super-roleplay/docs/bandas.md`; CNR `gangs/turfs.pwn` |
| Conquista | Solo en un horario anunciado y con gente de ambos bandos conectada | propia, contra el abuso de madrugada |
| Mercado negro | Compra lo robado; el punto cambia cada día | CRL2 `fence.pwn` |
| Asalto a camiones | La carga robada falta de verdad en la tienda | CNR `features/business/business.pwn` (exportaciones) |

### Ola 6 · Ocio (#37, #42, #44)
Muebles (SRP `furniture_shop.inc`), carreras (CRL2 `race.pwn`), torneos con bote
(Medieval `events-contests.pwn`) y empleado de la semana (SRP `jobs_best_employees.inc`).

## Lo que no entra
| Sistema | Dónde se vio | Por qué no |
|---|---|---|
| VIP con más trabajos, vehículos o casas | Super Roleplay, SF-CNR | Es pagar por ventaja |
| Jugadores falsos para aparentar gente | MihanRP | Engaña a quien entra |
| Cien territorios | Super Roleplay | Vacíos con poca gente |
| Zonas de combate libre | MihanRP, LSG | Rompen el rol |
| Muerte permanente, enfermedades | Medieval | Castigan al público general (#1) |
| Robar con un comando y esperar | varias | No hay decisión ni riesgo |
| Bolsa de acciones | SF-CNR `stocks.pwn` | Sin negocios de jugadores no significa nada; revisar tras la ola 5 |

## Qué aporta cada gamemode
| Repositorio | Punto fuerte | Licencia |
|---|---|---|
| neetoons/samp-super-roleplay | RP completo en español: trabajos, heridas, bandas | MIT |
| DignitySAMP/medieval-roleplay | Mundo vivo: encargos, oficios, grupos, eventos | BSD-3 |
| OpenRoleplay/OpenRP.Framework | Arquitectura por módulos: banco, teléfono, 911, clima | LGPL-3 |
| fghouri/sf-cnr | Policía y ladrones, robos, negocios | MIT |
| PatrickGTR/gta-open | Interfaz, minijuegos, daño en el servidor | Apache-2 |
| krustowski/crazy-race-life-2 | Misiones por eventos, NPC, pruebas | MIT |
| Southclaws/ScavengeSurvive | Interacción con pocas teclas | MPL-2 |
| Open-GTO/Open-GTO | Niveles, camiones, competiciones | Creative Commons |
| eakwarp/valakas-trucker | Transporte, convoyes, averías | GPL-3 |
| W-Codyz/KHUPHO5_OMP | Valoración de taxistas, oficios | Apache-2 |
| WroxExM/DubaiRoleplay-V2 | Interfaz, concesionario y territorios | MIT |
| inject3r/mihanrp | Facciones, accesorios | MIT |
| vsbenas/LSG | Minijuegos y eventos (2010–2026) | MIT |
| NextGenerationGaming, aujiz11/NGG-NewEra | Facciones clásicas a gran escala | sin licencia |
| seanny/SC-RP, XiaoNiaoa/openmp-SC-RP | RP clásico de referencia | sin licencia |
| nSystemz/Nemesus-Roleplay-Legacy | RP alemán con muchos trabajos | CC BY-NC-SA |
| najuaircrack/AKRP-V5 | RP reciente para open.mp | todos los derechos reservados |
| diogomartino/Paradise-City, ilhamjaya08/diversity, ReinanHS/samp-rpg | Propiedades, seguros, trabajos | MIT |
| sirasjad/FC-RP, HariboInc/Basic-SAMP-Roleplay | Bases pequeñas | sin licencia |
| Southclaws/samp-prophunt | Minijuego suelto, útil para eventos | sin licencia |
| imshooter/3DAndreas | No es una gamemode: rutas, suelo y línea de visión en el servidor | MIT |

Las ocho primeras se revisaron a nivel de código en los sistemas citados; el resto, por su
documentación y lista de módulos.

**Se toman ideas, no código.** Todo se escribe de nuevo en C++ y TypeScript. De los repositorios sin
licencia, con derechos reservados, GPL o Creative Commons no se copian tampoco tablas de datos ni
coordenadas.

**3DAndreas** es candidato para la ola 2 (distancia real por carretera en el taxi, línea en el GPS).
Antes hay que comprobar que carga en nuestra imagen i386; ocupa unos 90 MB de memoria sin la malla
de navegación.

## Ola 1 en detalle

### 1.1 Hechos
- Migración `015_facts.sql`: `facts(id, character_id, kind, amount, x, y, created_at)`, con índice
  por personaje y fecha. `x, y` son opcionales y servirán a los barrios.
- `backend/src/facts/`: `record(client, characterId, kind, { amount, at })`, siempre **dentro de la
  transacción** de la acción. Si la acción se deshace, el hecho también.
- Tipos iniciales: `delivery`, `freight`, `packing`, `fish`, `fish_sold`, `food_bought`.
- `amount` cuenta unidades (pescados, cajas), no dinero.

### 1.2 Nivel del personaje
- Experiencia en `characters.xp`, sumada por `record`: reparto 10, transporte 20, caja 2, pez 3.
  Comprar y vender no dan.
- Nivel `n` desde `50·n·(n−1)`: 0, 100, 300, 600, 1000… Tope 50. Función pura con prueba.
- Es aparte del nivel de cada oficio, que sigue igual. Se ve en el tablón; subir da un aviso.

### 1.3 Misiones del día
- Tres por día, elegidas por (personaje, fecha): volver a entrar no las cambia. Nunca dos del mismo
  tipo. El día cambia a medianoche de `CITY_TIMEZONE` (por defecto `America/Bogota`).
- Catálogo: 3 repartos, 1 transporte, 5 cajas, 5 peces, vender 5 pescados, comprar algo de comer.
- El progreso se **calcula contando hechos** desde el comienzo del día; no hay contador aparte.
- Al completarse se paga sola, en la misma transacción que el hecho, una sola vez (clave primaria
  personaje + día + misión). Entre $60 y $150. Las tres: $150 más.

### 1.4 Paga por jugar
- El game server ya guarda cada 30 s. El backend suma ese tiempo solo si el personaje se movió más
  de 3 m desde el guardado anterior, y nunca más de 60 s por guardado.
- Cada 60 minutos activos: $100 + $10 por nivel, hasta $250. Máximo tres pagas por día.

### 1.5 Tablón
- **N** → Tablón («¿Qué hago ahora?»), o `/tablon`.
- Arriba, nivel y misiones con su progreso. Debajo, hasta cinco propuestas ordenadas por el
  backend: la tienda que más comida necesita, reparto, pesca, cajas. Elegir una marca el GPS.
- Las propuestas salen de datos reales: si ninguna tienda necesita comida, no se ofrece.

### 1.6 Teclas en pantalla
- Una sola tecla, **F**: la línea pequeña «F  Entrar a Casa» dice lo que hará, y la pulsación hace
  exactamente eso (misma función, `Interaction::actionFor`). Gana, por orden: lo que ya haces,
  algo en el suelo, el sitio donde estás (`features/spots.hpp`: nada se abre al pisarlo), un vecino
  (2 m), la puerta, el muelle y la persona de al lado (2,5 m). Todo punto a pie usa un mismo radio
  (`kSpotRadius`, 1,8 m). Con un vehículo a menos de
  4 m y más cerca que eso, no hay línea y F la usa el juego para subir. Sin nada, no se muestra.
- Reutiliza los proveedores de `Interaction`. Lo primario es de F; lo secundario (esta puerta, marcar o dejar un
  reparto) sale en «Aquí» de la Mochila (ventana **N**); el vehículo tiene su ficha (sección «Vehículo», a la que
  la N lleva al volante o a pie junto a uno); Tablón, GPS, Vehículo, Dinero y Ayuda son
  pestañas de esa misma ventana (`PersonalWindow`: cada feature registra su sección y pinta solo el contenido).
- Se recalcula si la persona se movió o cambió de estado (hasta cuatro veces por segundo) y, quieta,
  una vez por segundo; solo se repinta si cambia. No se ve al volante ni con un menú
  abierto.

### 1.7 Hora y clima
- La hora sale del reloj real: 24 horas del juego son 2 reales, igual para todos y tras reiniciar.
- Clima por tramos de 30 minutos, calculado del número de tramo: despejado la mayoría, nublado,
  lluvia y niebla pocas veces. Nunca tormenta de arena. Función pura con prueba.
- Es lo propio del juego, así que vive en el game server. En interiores, hora fija y despejado.
- La hora del juego se ve junto a la zona.

### Terminado cuando
- [x] Pruebas del backend y de C++ en verde, incluidas: hecho deshecho con su transacción, misión
      pagada una sola vez con dos llamadas simultáneas, paga que no cuenta a quien está quieto, y
      saldo igual a la suma de movimientos.
- [x] `docs/economia.md`, `README.md` y la lista de `docs/beta.md` al día.
- [x] `Prueba` entra con una misión a medias para ver el progreso.
- [x] El entorno local arranca con la versión nueva.

## Ola 1 · Pasada de calidad
La primera versión cumple las reglas pero se siente mínima. Esta pasada la convierte en algo que
apetece jugar. Sigue valiendo todo lo de arriba; aquí se dice **cómo se ve, cómo suena y qué cambia
de una vez a otra**.

Criterio para cada pieza: se entiende sin leer el chat, responde al instante (imagen y sonido), y la
quinta vez no es igual que la primera.

### Etapa A · Lo que se ve y lo que te piden

**A0. Arreglos**
- La paga por jugar no cuenta a quien trabaja quieto (pescar, preparar cajas). Un guardado también
  es activo si hubo algún hecho desde el anterior.
- La hora se envía solo cuando cambia el minuto del juego o alguien entra o sale de un interior.

**A1. Avisos**
- Columna a la derecha, bajo el dinero: hasta tres tarjetas, la nueva empuja a las demás y el resto
  espera en cola. Cada una: franja de color, título corto y una línea. Entra deslizándose en pocos
  pasos y dura 5 s.
- Tipos: dinero (verde), misión (dorado), nivel (dorado, más grande), aviso (gris), problema (rojo).
  Cada tipo, su sonido del juego.
- El dinero que entra o sale aparece junto al contador (`+$80`) y se desvanece.
- `rp.common.Progress` deja de llevar frases sueltas: cada nota lleva tipo, título y texto.
- El chat queda para hablar: los resultados del trabajo pasan a avisos.
- Referencia: gta-open `ui_gamefeed.inc`.

**A2. Experiencia y lo que abre**
- Al ganar experiencia aparece arriba una barra fina que se llena desde donde estaba, con «Nivel 3» y
  «+10», y se va a los 4 s. Al subir, se completa, suena y sale el aviso grande con lo que se abre.
- Cada nivel bajo abre algo que se juega, nunca poder en combate:

| Nivel | Abre |
|---|---|
| 2 | Paquetes urgentes |
| 3 | Paquetes frágiles |
| 4 | Rutas de tres paradas |
| 5 | Encargos difíciles de los vecinos |
| 7 | Pesca nocturna de especies raras |
| 10 | Título «Conocido en la ciudad» en el tablón |

**A3. Vecinos con encargos** (sustituyen a «haz X veces»)
- Cinco personas fijas en la ciudad, como actores con nombre flotante y postura propia. Con **F** se
  habla con ellas: saludan distinto según la hora, el clima y si ya les ayudaste.
  **Doña Marta** (Súper del Aeropuerto), **Chucho** (central de reparto), **Don Aurelio** (muelle),
  **Yesenia** (almacén), **Profe Iván** (junto al punto de llegada).
- Al menos 15 encargos con título, dos o tres frases y de uno a tres **pasos en orden**. Ejemplo,
  *La nevera vacía*, de Doña Marta: pesca 3 → véndelos en un 24/7 → llévale comida a una tienda.
- Algunos tienen condición: de noche, con lluvia, sin dejar caducar ningún paquete.
- Tres por personaje y día como hasta ahora: uno corto, uno medio y uno largo, de vecinos distintos.
  Todos se pueden terminar a solas. Pagan según el esfuerzo, entre $60 y $260.
- El avance sigue saliendo de los hechos, recorridos en orden con una función pura. Cada paso
  terminado da un aviso y marca solo el siguiente si no hay otra marca en uso.
- **Racha:** días seguidos con al menos un encargo, +10 % por día hasta +50 %. Faltar un día la baja a
  la mitad, no la borra.
- **Meta de la ciudad:** cada semana una común («Llenar las despensas: 200 raciones»), ajustada a
  cuánta gente jugó la semana anterior. Quien aportó un mínimo cobra desde el tablón, una vez.

**A4. Clima y hora que importan**
- El backend calcula la misma hora y el mismo clima que el juego, con una prueba a cada lado sobre los
  mismos valores. Los hechos guardan si era de noche y qué clima hacía.
- Con lluvia: mejor pesca y mejores propinas. De noche: otras especies y otros encargos. Con niebla:
  más plazo en los urgentes. El tablón lo dice: «Llueve: buen momento para pescar».

**A5. Tablón de verdad**
- Cabecera: nivel, barra de experiencia, racha, y la hora con el clima que viene.
- Tres tarjetas de encargo con el retrato del vecino (vista previa del modelo), título, paso actual,
  barra de avance y paga. Pulsar una marca el sitio del paso actual.
- Columna «Ahora mismo»: propuestas con distancia, paga aproximada y el motivo («quedan 3 raciones»).
- Pie: la meta de la ciudad con su barra y el botón de cobrar.
- También completo en menús clásicos (`/menus`).

### Etapa B · Trabajos que no son ir de A a B

> **Cambio de rumbo (diciembre de 2026):** el reparto (B1) y las cajas y el transporte (B3) se sustituyeron por
> rutas de trabajo en equipo (`backend/src/work/`, `docs/economia.md`). La pesca (B2) sigue. La cadena de
> suministro volverá más adelante.

**B1. Reparto**
- En la central se elige entre tres pedidos: destino, distancia, tipo y paga. Cambian cada pocos
  minutos y no se pueden volver a tirar pidiendo otra vez.
- Tipos: normal; **urgente** (extra que baja con el tiempo, con cuenta atrás); **frágil** (cada golpe
  del vehículo le quita estado, visible en pantalla); **ruta** de tres paradas.
- Al llegar te bajas: llevas la caja en brazos hasta la puerta, donde espera alguien. Se
  entrega solo al llegar, con animación y una frase según cómo llegó el paquete.
- **Propina** calculada en el backend: rapidez, estado y clima. Se ve separada de la paga.
- La moto se carga a la vista con una caja detrás.

**B2. Pesca**
- Caña en la mano, postura y sonidos. Al picar, pelea corta: mantener y soltar **espacio** para dejar
  la marca dentro de la zona hasta cansar al pez. Los grandes se mueven más y cansan más.
- Es la primera pieza del motor de **destreza**: componente propio, que la ola 2 reutiliza.
- Al menos ocho especies con peso, según hora, clima y nivel, incluidas dos raras. El precio depende
  de la especie y del peso.
- Marca personal por especie y récord de la ciudad, anunciado a todos cuando cae.

**B3. Cajas y transporte**
- Preparar una caja usa la destreza en lugar de repetir una tecla; hacerlo bien da más ritmo, no más
  dinero por caja.
- El transporte muestra el estado de la carga igual que los frágiles.

### Límites
- Los pagos por minuto no suben más de un 25 % sobre los de ahora; se deja la cuenta en
  `docs/economia.md`.
- El juego informa de golpes y resultado de la destreza; el backend limita lo que acepta como creíble.
- Nada de esto puede dejar a alguien sin poder moverse, con algo en las manos o con una ventana fija
  tras morir, desconectarse, subir a un vehículo o fallar la red.
