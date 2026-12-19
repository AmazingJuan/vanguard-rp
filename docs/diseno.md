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
2. Se juega con **Y**, sin memorizar comandos. El comando es solo un atajo.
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
| 1.6 Teclas en pantalla | Cerca de algo aparece «Y  Repartir un paquete» | `Southclaws_ScavengeSurvive/gamemodes/sss/core/ui/key-actions.pwn` |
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
- **Y** → «¿Qué hago ahora?», o `/tablon`. Primera opción del menú a pie.
- Arriba, nivel y misiones con su progreso. Debajo, hasta cinco propuestas ordenadas por el
  backend: la tienda que más comida necesita, reparto, pesca, cajas. Elegir una marca el GPS.
- Las propuestas salen de datos reales: si ninguna tienda necesita comida, no se ofrece.

### 1.6 Teclas en pantalla
- Cuando hay algo propio del lugar, una línea pequeña: «Y  Repartir un paquete». Con varias,
  la primera y «+2». Sin nada, no se muestra.
- Reutiliza los proveedores de `Interaction`. Las opciones que están en todas partes (GPS, ayuda,
  tablón, dinero) se marcan como generales y no cuentan.
- Se recalcula una vez por segundo y solo se repinta si cambia. No se ve al volante ni con un menú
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
