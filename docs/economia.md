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
| Encargos de los vecinos: $60 a $260 cada uno, +10 % por día de racha hasta +50 % (`errand`) | Hecho |
| Meta de la semana: $200 una vez a quien aportó lo mínimo (`goal`) | Hecho |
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
minutos, así que con poca gente nunca queda cerrada del todo. Al revés, los clientes de la ciudad
compran una ración cada 3 minutos hasta dejarla en 12: una tienda llena se vacía sola en menos de una
hora y siempre queda sitio para un camión (si no, el trabajo y los encargos de transporte se
quedarían parados con poca gente). Entre 5 y 12 no se mueve. El pescado vendido a un 24/7 también
suma una ración.

## Encargos, racha, meta y paga
Tres encargos al día por personaje (uno corto de $60–90, uno medio de $110–160 y uno largo de
$200–260; elegidos con el personaje y la fecha, repartidos la primera vez que se piden y guardados en
`errand_days`). Cada uno se paga una sola vez, dentro de la misma transacción del hecho que lo
completa; la clave primaria de `errand_claims` (personaje, día, encargo) impide pagar dos veces
aunque lleguen dos llamadas a la vez. Las misiones de antes (`mission_claims`) ya no se pagan; quien
cobró una hoy entra con racha de un día y no cobra nada de más. Se quita el bonus de $150 «por las
tres»: la racha lo sustituye.

| Concepto | Cálculo | Cifra |
|---|---|---|
| Día típico (corto + medio + largo) | $70 + $130 + $220 | ≈ $420 |
| Mejor día sin racha | $90 + $160 + $260 | $510 |
| Mejor día con +50 % de racha | $510 × 1,5 | $765 |
| Racha | +10 % por día seguido desde el segundo, tope +50 % (día 6); un día perdido la baja a la mitad | hasta +50 % |
| Meta de la semana | una vez por personaje y semana, solo con aportación mínima | $200 por semana (≈ $29 al día) |
| Paga por jugar | $100 + $10 por nivel (tope $250), 3 al día | hasta $750 al día |

La paga por jugar solo suma tiempo si el personaje se movió más de 3 m desde el guardado anterior (o
trabajó, aunque estuviera quieto) y nunca más de 60 s por guardado; con tres pagas en el día no
acumula más (`paydays`). Los encargos se suman al trabajo, no lo sustituyen: el trabajo de cada
oficio sigue pagándose igual y el encargo es un extra por hacerlo en cierto orden.
Máximo por día, sin contar el trabajo ni la meta: $765 en encargos y $750 en pagas. La meta de la
semana nunca se cobra más de una vez porque `goal_claims` tiene (personaje, semana) como clave.

## Ritmo esperado
Estimado sobre el papel, sin medir: un reparto deja $40–80 en uno o dos minutos y la pesca unos
$10 por captura. Como referencia, una casa de $1500 son unos 25 repartos. Revisar con la beta.

## Reglas
- Toda operación lleva una clave de idempotencia: repetirla no mueve dinero dos veces.
- El dinero que muestra el cliente es solo un reflejo; cambiarlo con trampas no tiene efecto en el saldo.
