# Economía

El backend es la única autoridad sobre el dinero. Cada movimiento queda en `money_movements`
y el saldo de un personaje es siempre la suma de sus movimientos (hay una prueba que lo comprueba).

## Por dónde entra dinero
| Origen | Estado |
|---|---|
| Dinero inicial al crear un personaje (500 en efectivo, 2000 en banco) | Hecho |
| Concesión del staff (`/dardinero`, rango 3) | Hecho |
| Venta de una propiedad a la ciudad (la mitad del precio) | Hecho |
| Venta de objetos en tiendas | Hecho |
| Venta de un vehículo al concesionario (la mitad del precio) | Hecho |
| Reparto: $20 + $0,04 por metro, +10 % por nivel (hasta +50 %) | Hecho |
| Pesca: $8 el pescado y $35 el grande, al venderlos | Hecho |
| Preparar cajas de comida: $8 cada una, una cada 8 s, hasta llenar el almacén (60) | Hecho |
| Transporte de comida: $30 + $0,04 por metro, +$3 por caja preparada por jugadores, +$1 por importada | Hecho |
| Misiones del día: $60 a $150 cada una, $150 más por las tres (`mission`, `mission_bonus`) | Hecho |
| Paga por jugar: cada hora activa, $100 + $10 por nivel (hasta $250), 3 al día (`payday`) | Hecho |
| Otros trabajos (#32, #33) | Pendiente |

## Por dónde sale
| Destino | Estado |
|---|---|
| Compra de propiedades | Hecho |
| Gastos médicos al morir ($100, o lo que se tenga) | Hecho |
| Comida, botiquines, chalecos y herramientas en tiendas | Hecho |
| Ropa ($60 a $400, una vez por conjunto) | Hecho |
| Vehículos ($600 a $12000) | Hecho |
| Combustible ($3 el litro), reparaciones y grúa ($150) | Hecho |
| Alquiler e impuestos | Pendiente |

## Cadena de comida (#22)
Almacén → camión → estantería de la tienda → cliente. Cada bocadillo, refresco o pizza vendido
gasta una ración; la tienda admite 30. Sin transportistas se repone sola hasta 5, a una cada dos
minutos, así que con poca gente nunca queda cerrada del todo. El pescado vendido a un 24/7 también
suma una ración.

## Misiones y paga
Tres misiones al día por personaje (calculadas con el personaje y la fecha, no sorteadas al entrar),
pagadas una sola vez cada una al cumplirse, dentro de la misma transacción que el hecho que las
completa. Tabla `mission_claims`: su clave primaria (personaje, día, misión) impide pagar dos veces.
La paga por jugar solo suma tiempo si el personaje se movió más de 3 m desde el guardado anterior y
nunca más de 60 s por guardado; con tres pagas en el día no acumula más (`paydays`).
Máximo por día, sin contar el trabajo: $490 en misiones y $750 en pagas.

## Ritmo esperado
Estimado sobre el papel, sin medir: un reparto deja $40–80 en uno o dos minutos y la pesca unos
$10 por captura. Como referencia, una casa de $1500 son unos 25 repartos. Revisar con la beta.

## Reglas
- Toda operación lleva una clave de idempotencia: repetirla no mueve dinero dos veces.
- El dinero que muestra el cliente es solo un reflejo; cambiarlo con trampas no tiene efecto en el saldo.
