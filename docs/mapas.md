# Mapeo del mundo

Los objetos, textos flotantes y pickups del mundo son archivos `maps/*.map`. No hay que recompilar
ni reiniciar: se guarda el archivo y un miembro del staff (rango 2) escribe `/mapas`.

## Formato

Una instrucción por línea, como las exportan los editores de mapas. Se admiten `//` y `/* */`.

```
CreateObject(modelo, x, y, z, rx, ry, rz, [dibujado])
CreateDynamicObject(modelo, x, y, z, rx, ry, rz, [mundo, interior, jugador, distancia, dibujado])
CreatePickup(modelo, tipo, x, y, z, [mundo])
CreateDynamicPickup(modelo, tipo, x, y, z, [mundo])
Create3DTextLabel("texto", color, x, y, z, distancia, [mundo, tras_paredes])
CreateDynamic3DTextLabel("texto", color, x, y, z, distancia,
    [INVALID_PLAYER_ID, INVALID_VEHICLE_ID, tras_paredes, mundo, interior])
```

(Cada instrucción va en una sola línea; la última está partida solo para que se lea.)

- `mundo` o `interior` en `-1`: se ve en todos.
- `distancia`: a cuántos metros aparece. Sin indicarla, los objetos usan 300.
- `jugador`, áreas y prioridades no se aplican.
- El archivo va en UTF-8. `\n` salta de línea y `{RRGGBB}` cambia el color.

Lo que no se entiende se deja fuera y `/mapas` dice el archivo y la línea. **No** se admiten todavía
materiales (`SetObjectMaterial`), quitar edificios del juego (`RemoveBuildingForPlayer`), objetos
móviles ni modelos propios.

## Límites

| | Total en `maps/` | A la vez por persona |
|---|---|---|
| Objetos | 40 000 | 900, los más cercanos |
| Textos | 4 000 | 500, los más cercanos |
| Pickups | 1 500 | los reparte open.mp |

## Cómo funciona

El backend lee y valida los archivos. El game server reparte los objetos y textos por jugador según
la distancia, el interior y el mundo (`game-server/src/domain/scenery.hpp`). Los pickups son
globales: open.mp ya los muestra por distancia.

Se descartó portar [samp-streamer-plugin](https://github.com/samp-incognito/samp-streamer-plugin):
su lógica de streaming depende de Pawn y habría que reescribirla, y el resto arrastra Boost y Eigen.
