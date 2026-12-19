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
  - [ ] Tablón (**Y** → primera opción, o `/tablon`): cabe en pantalla, las misiones y el nivel se
        leen, elegir una propuesta marca el radar y no pisa la marca de la guía.
  - [ ] `Prueba` entra con una misión a medias; al completarla sale el aviso dorado en el chat y el
        dinero que muestra el cliente coincide con `/dinero`.
  - [ ] Subir de nivel avisa (poner `xp` a 95 en la base y hacer un reparto).
  - [ ] Teclas en pantalla: «Y  Repartir un paquete» junto a la central, «Pescar» en el muelle;
        no tapa el aviso ni la columna de la zona; desaparece al subir a un vehículo y con una
        ventana abierta; «+N» cuando hay varias cosas.
  - [ ] Paga por jugar: andar un rato, esperar al guardado (30 s) y ver que suma; quieto no suma. Para
        no esperar una hora: `UPDATE characters SET active_seconds = 3590 WHERE name = 'Carlos_Prueba'`.
  - [ ] Hora y clima: la hora junto a la zona avanza y coincide entre dos clientes; el cielo no
        parpadea al fijar la hora cada segundo; lluvia y niebla se ven bien y se avisan dos minutos
        antes; dentro de un interior la luz es fija; nunca tormenta de arena.
  - [ ] Con 40 llamadas por 10 s por jugador: abrir el tablón repetidamente no dispara «Vas muy
        rápido» en uso normal.
