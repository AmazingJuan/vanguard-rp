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
- [ ] Cadena de comida: preparar cajas, camión hasta una tienda, comida que se agota.
- [ ] Que el almacén del puerto quede a ras de suelo y el camión no aparezca encajado.
- [ ] Anticheat sin falsos positivos: puertas, morir, `/tp`, conducir rápido, caídas, ascensos a
      vehículos y saltar de uno en marcha.
- [ ] `/espectar` y volver al mismo sitio con la misma vida.
- [ ] Reportar con **Y**, `/reportes`, `/bannick`, `/desban`.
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
  - [ ] Tablón (**Y** → primera opción, o `/tablon`): cabe en pantalla a 640x448, no tapa chat, radar,
        contadores ni tarjetas; las tres tarjetas se leen; pulsar la cara de un vecino marca el
        radar y no pisa la marca de la guía; el botón de la meta aparece solo si se puede cobrar;
        `/menus` da la lista equivalente.
  - [ ] Los retratos del tablón muestran de verdad a cada vecino (modelo de personaje en un
        text draw; si salen en blanco, cambiar el id del skin).
  - [ ] Vecinos (sin comprobar en cliente): que cada actor esté en un sitio libre (no dentro de
        una pared, un banco o un cono), mire hacia donde se espera y mantenga su postura
        (`DEALER_IDLE`, `leanIDLE`, `Idlestance_old`, `Coplook_loop`, `Coplook_think`); que los
        skins 10, 29, 200, 56 y 240 sean personas distintas y adecuadas; que el nombre flotante se
        lea; **Y** → «Hablar con …» solo a menos de 5 m.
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
  - [ ] Subir de nivel avisa (poner `xp` a 95 en la base y hacer un reparto).
  - [ ] Teclas en pantalla: la línea «Y  Entrar a …» junto a una puerta, «Pescar» en el muelle, «Hablar
        con …» junto a un vecino; ya no sale nada de la central ni del concesionario; no
        tapa el aviso ni la columna de la zona; desaparece al subir a un vehículo y con una ventana abierta.
  - [ ] Y (toque): en la puerta entra y sale igual que F; en el muelle pesca al instante, sin lista;
        un segundo toque seguido no repite; junto a la central o el concesionario no hace nada; en el almacén prepara otra caja.
  - [ ] Y (mantener ~0,4 s): se abre la lista mientras sigue pulsada y al soltar no hace nada más;
        trae el menú de la puerta, las acciones de las personas y las ventanas de los sitios.
  - [ ] Apuntar a otro jugador (a menos de 4 m) y tocar Y abre su menú: saludar, dar dinero, enseñar
        identificación, reportar. Probar con y sin arma en la mano (si sin arma no apunta, anotarlo).
  - [ ] Central de reparto: al pisar el icono se abre la ventana sola, una vez; cerrarla con X o Esc y
        seguir dentro no la reabre; salir del círculo y volver a entrar sí. Con `Prueba2` (nueva) sale
        solo «Empezar»; con otro personaje, tres tarjetas con tipo, destino, distancia y paga.
  - [ ] Cada tipo de pedido se puede completar: normal; urgente (el texto dice el tiempo que queda);
        frágil (siempre llega «como nuevo»: aún no se cuentan los golpes); ruta (al llegar a una parada
        marca la siguiente y solo paga la última). Entregar es automático al llegar a la marca.
  - [ ] Con un paquete en marcha, volver a la central ofrece «Marcar» o «Dejarlo», no pedidos nuevos.
  - [ ] Aparecer, morir y reaparecer, entrar por una puerta o conectarse encima de un icono no abre su
        ventana; ir en moto sobre ella, pescar o tener la mochila abierta tampoco.
  - [ ] Almacén de alimentos y concesionario/depósito: pisar el icono abre su ventana; «Preparar una
        caja» y «Llevar comida» siguen funcionando.
  - [ ] Tiendas: en un 24/7, el bar, la hamburguesería y la pizzería, el mostrador tiene su icono y al
        pisarlo abre la tienda (en dos puertas distintas al mismo interior); lo del mostrador (posición
        sacada de Optimus) cae donde está la caja. Tienda de ropa y de armas: tocar Y dentro abre la tienda.
  - [ ] Líneas de rol automáticas («* Nombre mete el paquete en la moto *»…) a quien está cerca, como
        /me; como mucho una cada 3 s; no salen si el servidor rechaza la acción.
  - [ ] Morir, subir a un vehículo o abrir una ventana con Y pulsada no deja acciones a medias; con
        /menus el toque y la lista funcionan igual.
  - [ ] Paga por jugar: andar un rato, esperar al guardado (30 s) y ver que suma; quieto no suma. Para
        no esperar una hora: `UPDATE characters SET active_seconds = 3590 WHERE name = 'Carlos_Prueba'`.
  - [ ] Hora y clima: la hora junto a la zona avanza y coincide entre dos clientes; el cielo no
        parpadea al fijar la hora cada segundo; lluvia y niebla se ven bien y se avisan dos minutos
        antes; dentro de un interior la luz es fija; nunca tormenta de arena.
  - [ ] Con 40 llamadas por 10 s por jugador: abrir el tablón repetidamente no dispara «Vas muy
        rápido» en uso normal.
