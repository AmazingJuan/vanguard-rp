# Beta cerrada

## Antes de invitar
- [ ] Probar en el juego lo pendiente (ver abajo).
- [ ] Desplegar (`docs/produccion.md`) con `BETA_PASSWORD` y `ALERT_WEBHOOK_URL`.
- [ ] Copiar las copias de seguridad fuera del servidor.
- [ ] Crear el Discord y poner a alguien más de staff (`/rango nombre 1`).

## Discord
Canales: `#anuncios`, `#reglas`, `#ayuda`, `#fallos`, `#alertas` (privado, con el webhook).

Mensaje para `#reglas` (las mismas que `/reglas` en el juego):

1. Actúa como tu personaje: lo de fuera del juego va en `/b`.
2. No mates ni ataques sin un motivo dentro de la historia.
3. Valora tu vida: con un arma delante, nadie se hace el héroe.
4. No uses lo que tu personaje no puede saber.
5. Sin insultos fuera de rol, acoso ni discriminación.
6. Sin trampas ni aprovechar fallos: repórtalos con `/bug`.
7. ¿Alguien no cumple? `/reportar id motivo`, sin discutir en el chat.

## Cada día
- `/reportes` y `/bugs` en el juego.
- Cuánta gente nueva vuelve al día siguiente (desde `infra/`):
  ```bash
  docker compose -p vanguard -f docker-compose.yml -f docker-compose.prod.yml exec -T backup \
    psql < scripts/retention.sql
  ```

## Pendiente de probar con un cliente real
- [ ] Modo `AIRPORT_TEST` (ver README): que las doce puertas, los sitios y los vecinos de la acera del aeropuerto
      queden a ras de suelo y sin nada encima; que los
      vehículos del concesionario y del depósito aparezcan en la calzada.
- [ ] Paradas de las rutas en la ciudad (no en el aeropuerto): que se llegue con camión y autobús, sobre todo las
      gasolineras de las afueras, y que los vehículos prestados aparezcan bien en la calzada.
- [ ] Anticheat sin falsos positivos: puertas, morir, `/tp`, conducir rápido, caídas, ascensos a
      vehículos y saltar de uno en marcha.
- [ ] `/espectar` y volver al mismo sitio con la misma vida.
- [ ] Reportar con **F** junto al jugador, `/reportes`, `/bannick`, `/desban`.
- [ ] La contraseña de la beta.
- [ ] Usar una máquina de refrescos: la vida vuelve atrás (se queda registrado, sin expulsar).
- [ ] Ola 1 (ver `docs/diseno.md`), nada de esto se ha visto en un cliente:
  - [ ] Pesca (B2), sin comprobar en cliente: la barra de destreza (a la derecha, bajo las tarjetas;
        `kSkill` en `domain/layout.hpp`) no tapa nada y marcador y zona se mueven suaves al mover
        los text draws; ESPACIO (`Key::SPRINT`) sube el marcador; la dificultad se siente bien.
  - [ ] Pesca, ids de memoria: caña `18632` en la mano derecha (hueso 6, slot 9, desplazamiento en
        `features/fishing.hpp`), animación `PED/IDLE_stance` como postura, sonidos 1053 (lanzar) y
        1056 (pica). Cambiarlos si no se ven o suenan bien.
  - [ ] Pesca, limpieza: morir, desconectar, subir a un vehículo, abrir un menú, alejarse del muelle,
        «Recoger el sedal» y cortar la red en plena pelea o esperando al anzuelo dejan sin barra, sin
        caña, sin animación y con control; una pelea abandonada no deja el anzuelo colgado. La tarjeta
        de captura (especie, peso, tamaño, récord personal) se lee y el aviso de récord llega a todos.
  - [ ] Tablón (**N** → Tablón, o `/tablon`): cabe en pantalla a 640x448, no tapa chat, radar,
        contadores ni tarjetas; las tres tarjetas se leen; pulsar la cara de un vecino marca el
        radar y no pisa la marca de la guía; el botón de la meta aparece solo si se puede cobrar;
        `/menus` da la lista equivalente.
  - [ ] Los retratos del tablón muestran de verdad a cada vecino (modelo de personaje en un
        text draw; si salen en blanco, cambiar el id del skin).
  - [ ] Vecinos (sin comprobar en cliente): que cada actor esté en un sitio libre (no dentro de
        una pared, un banco o un cono), mire hacia donde se espera y mantenga su postura
        (`DEALER_IDLE`, `leanIDLE`, `Idlestance_old`, `Coplook_loop`, `Coplook_think`); que los
        skins 10, 29, 200, 56 y 240 sean personas distintas y adecuadas; que el nombre flotante se
        lea; **F** → «Hablar con …» solo a menos de 2 m (y su texto flotante dice «[F] Hablar»).
  - [ ] Tarjetas de avisos: entran en pocos pasos sin parpadear, no tapan los contadores del juego,
        se van a los 5 s, no se quedan al morir ni al cerrar sesión; la barra de experiencia y el
        «+$» junto al dinero se leen.
  - [ ] Sonidos de las tarjetas (ids sin comprobar): 1057 dinero, 1058 encargo, 1083 nivel, 1055
        problema, 1054 información. Cambiarlos en `domain/feed_model.hpp` si suenan mal.
  - [ ] `Prueba` entra con un encargo en su segundo paso; al venderlo sale la tarjeta de «Encargo
        cumplido», el dinero que muestra el cliente coincide con `/dinero` y la racha pasa a 3.
  - [ ] Clima: los ids del juego usados (despejado 1, nublado 4, lluvia 8, niebla 9) son de memoria;
        que la hora del cliente coincida con la del backend (puede haber un desfase de segundos) y
        que un encargo «con lluvia» se cumpla cuando el cielo del juego llueve.
  - [ ] Subir de nivel avisa (poner `xp` a 95 en la base y hacer una ruta).
  - [ ] F, la única tecla: la línea «F  …» dice lo que hace y F hace eso (puerta, «Pescar», «Hablar con …»,
        «Recoger …», «Interactuar con …» junto a un jugador); no tapa el aviso ni la columna de la zona;
        se actualiza al instante tras pulsar y al cerrar una ventana; no sale al volante ni con ventana. Y no hace nada.
  - [ ] F con un vehículo a menos de ~4 m (más cerca que la puerta, el muelle...): no hay línea y solo sube
        al vehículo, sin hacer además otra cosa; alejándote 5 m vuelve la acción.
  - [ ] Puertas: F entra y sale; una puerta en venta cerrada abre su menú con el precio en el cartel; el cartel
        dice «[F]». Un segundo F seguido no repite.
  - [ ] Ventana N: un solo marco con pestañas Mochila, GPS, Tablón, Vehículo (con vehículo propio o junto a uno), Dinero,
        Ayuda; la activa en dorado; cambiar de pestaña no cierra la ventana ni parpadea el ratón; «Aquí» (en
        la Mochila) solo sale con algo y cierra la ventana antes de actuar; cabe en 640x448 sin tapar chat ni
        radar; `/menus` da lo mismo como lista con las otras pestañas al final.
  - [ ] Mochila: las 10 fichas, nombres y «EN MANO» se leen bien; el clic responde en toda la ficha, también sobre el
        nombre; la caña y el pescado se ven bien colocados en la mano (si no, ajustar `Hand::draw`), desaparecen al
        subir a un vehículo y vuelven al bajar, al reaparecer y al reconectar.
  - [ ] Recarga: el contador incluye desde el principio los cargadores de la mochila; al vaciar uno, el juego recarga con el arma en la mano y la mochila tiene uno menos; soltar un cargador lo baja
  - [ ] Cajas: `/armas` las crea llenas o vacías; F abre la del suelo; sacar, meter y «Cargar en brazos»; con ella no se
        dispara, corre ni conduce; F la deja; cae al subir a un vehículo, morir o desconectarse, con todo dentro
  - [ ] Armas: `/armas` crea; clic en el arma la saca y la guarda; la rueda cambia entre corta, larga y puños; la larga se ve
        bien en la espalda (si no, `Weapons::showBack`); las balas de la ficha bajan al disparar y se conservan al
        reconectar; al morir cae la que estaba fuera; nadie es expulsado por el anticheat con un arma legítima; los
        iconos de los cargadores (modelos 19995 y 19832, de memoria) se reconocen.
  - [ ] Ficha del vehículo (N al volante o junto a uno): un clic apaga el motor al volante y abre los seguros a pie;
        lo imposible sale en gris y al tocarlo dice por qué; se actualiza tras cada acción; un ajeno solo enseña
        modelo y «Cerrado, no es tuyo»; cerrar desde dentro no echa a nadie. Ver en cliente: que conducir con el
        cursor abierto sea aceptable y que ESC lo cierre (si molesta, abrir solo por debajo de cierta velocidad).
  - [ ] Tarjetas de GPS y Vehículos: los modelos de edificio (hospital, aeropuerto, ayuntamiento, comisaría) se
        ven enteros y reconocibles; si salen cortados o vacíos, ajustar `Place::zoom` o el modelo. Pulsar marca
        el sitio, avisa y cierra; «Quitar marca» aparece solo con marca activa.
  - [ ] Central de trabajo: F junto al icono abre la ventana con los tres trabajos, su paga y a quién invitar.
  - [ ] Basurero: bajar junto al contenedor y quedarse 3 s; autobús y camión: detener el vehículo. Sale el aviso,
        se marca la parada siguiente. Tras la última, «Vuelve a la central»: al detenerse frente a ella se cobra,
        el vehículo desaparece y quedas a pie cerca del icono.
  - [ ] En equipo: el invitado acepta, sube al vehículo y cobra un 25 % más; si se aleja, cobra menos.
  - [ ] Con una ruta en curso, Tablón (y N → Aquí) ofrece «Marcar» y «Dejar»; dejar pide confirmación.
  - [ ] Alejarse más de 40 m del vehículo (o entrar a un interior) abre una cuenta atrás de 2:00 y lo marca en el
        radar; volver la quita; a cero, el trabajo se cancela y el vehículo desaparece.
  - [ ] Si el vehículo explota, se cancela al momento. Si lo conduce otro, se le saca.
  - [ ] Al salir del servidor se cancela: al volver, F en la central ofrece los trabajos desde cero.
  - [ ] Concesionario y depósito: F junto al icono abre su ventana.
  - [ ] Tiendas: en un 24/7, el bar, la hamburguesería y la pizzería, F en el icono del mostrador abre la
        tienda (en dos puertas distintas al mismo interior); la posición (sacada de Optimus) cae donde
        está la caja; en la puerta de salida gana la puerta. Tienda de armas (mostrador en 296.4, -38.5) y de ropa (probador en 207.3, -100.3): igual, y
        sin F en cualquier parte; comprar lejos del mostrador dice «Acércate al mostrador.».
  - [ ] Líneas de rol automáticas («* Nombre abre las puertas del autobús *»…) a quien está cerca, como
        /me; como mucho una cada 3 s; no salen si el servidor rechaza la acción.
  - [ ] Morir, subir a un vehículo o abrir una ventana con F pulsada no deja acciones a medias.
  - [ ] Paga por jugar: andar un rato, esperar al guardado (30 s) y ver que suma; quieto no suma. Para
        no esperar una hora: `UPDATE characters SET active_seconds = 3590 WHERE name = 'Carlos_Prueba'`.
  - [ ] Hora y clima: la hora junto a la zona avanza y coincide entre dos clientes; el cielo no
        parpadea al fijar la hora cada segundo; lluvia y niebla se ven bien y se avisan dos minutos
        antes; dentro de un interior la luz es fija; nunca tormenta de arena.
  - [ ] Con 40 llamadas por 10 s por jugador: abrir el tablón repetidamente no dispara «Vas muy
        rápido» en uso normal.
