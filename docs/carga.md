# Carga y sesiones largas

`./infra/load-test.sh` levanta un backend y una base desechables, simula personas jugando y falla
si hay errores o el p95 pasa de 250 ms. Deja la memoria cada 15 s en `infra/load-memory.csv`.

```bash
PLAYERS=50 MINUTES=1 ./infra/load-test.sh       # rápida
PLAYERS=50 MINUTES=1440 ./infra/load-test.sh    # 24 horas
```

## Medición del 2026-12-19
50 personas, 1 minuto, una acción por segundo cada una, en la máquina de desarrollo: unas 3.500
llamadas, ningún fallo, p95 de 12 ms o menos. Memoria al final: backend 64 MiB, base 36 MiB.

## Lo que no mide
- **El juego con clientes conectados.** No hay clientes simulados de SA-MP (open.mp trae un componente de NPCs que no se ha probado
  para esto). Los ciclos del juego
  se miden solos (alerta si uno pasa de 200 ms): hay que mirarlo durante la beta.
- **24 horas seguidas.** Falta hacer esa pasada; la memoria del juego, además, con
  `docker stats` durante una sesión real.
