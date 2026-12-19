# Economía

El backend es la única autoridad sobre el dinero. Cada movimiento queda en `money_movements`
y el saldo de un personaje es siempre la suma de sus movimientos (hay una prueba que lo comprueba).

## Por dónde entra dinero
| Origen | Estado |
|---|---|
| Dinero inicial al crear un personaje (500 en efectivo, 2000 en banco) | Hecho |
| Concesión del staff (`/dardinero`, rango 3) | Hecho |
| Trabajos (#32, #33) | Pendiente |

## Por dónde sale
| Destino | Estado |
|---|---|
| Gastos médicos al morir | Pendiente |
| Combustible, comida, ropa, alquiler e impuestos | Pendiente |

**Importante:** hoy no hay ningún sumidero. Antes de añadir trabajos hay que tener al menos uno,
o los precios perderán sentido.

## Reglas
- Toda operación lleva una clave de idempotencia: repetirla no mueve dinero dos veces.
- El dinero que muestra el cliente es solo un reflejo; cambiarlo con trampas no tiene efecto en el saldo.
