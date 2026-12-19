/// Errands of the neighbours, with no database or game: what they ask, how far a
/// person is along (counted from facts, in order) and what each day brings.
import { createHash } from 'crypto';
import type { FactKind } from '../facts/facts';
import { DEPOT, FISHING_SPOT, Point } from '../jobs/job.rules';
import type { NeighbourId } from '../neighbours/neighbours.rules';
import { WAREHOUSE } from '../supply/supply.rules';
import { PLACES, PlaceKind } from '../vehicles/vehicle.rules';

export type Length = 'short' | 'medium' | 'long';
export type Condition = 'night' | 'rain';

const FUEL = PLACES.find((p) => p.kind === PlaceKind.FUEL)!;
const WORKSHOP = PLACES.find((p) => p.kind === PlaceKind.WORKSHOP)!;

export interface Place {
  name: string;
  position: Point;
}

const AT = {
  depot: { name: 'Central de reparto', position: DEPOT },
  pier: { name: 'Muelle de pesca', position: FISHING_SPOT },
  warehouse: { name: 'Almacén de alimentos', position: WAREHOUSE },
  fuel: { name: FUEL.name, position: FUEL.position },
  workshop: { name: WORKSHOP.name, position: WORKSHOP.position },
} satisfies Record<string, Place>;

export interface Step {
  kind: FactKind;
  amount: number;
  /// What the card says, short, in the imperative.
  label: string;
  /// Where to go for it, if it is a fixed place.
  place?: Place;
  /// Only facts of that kind of moment count.
  when?: Condition;
}

export interface Errand {
  id: string;
  neighbour: NeighbourId;
  title: string;
  /// What the neighbour says when asking, and when it is done.
  asks: string;
  thanks: string;
  length: Length;
  /// Before the streak.
  pay: number;
  steps: Step[];
  /// A parcel that expires sends the errand back to the start.
  clean?: boolean;
  minLevel?: number;
}

/// What a person must have for an errand to be completable.
export type Need = 'rain' | 'refuel' | 'repair' | 'clothes';
export type Eligibility = Record<Need, boolean>;
export const EVERYTHING: Eligibility = { rain: true, refuel: true, repair: true, clothes: true };

export function needsOf(errand: Errand): Need[] {
  const needs = new Set<Need>();
  for (const step of errand.steps) {
    if (step.when === 'rain') needs.add('rain');
    if (step.kind === 'refuel' || step.kind === 'repair' || step.kind === 'clothes') {
      needs.add(step.kind === 'clothes' ? 'clothes' : step.kind);
    }
  }
  return [...needs];
}

/// Short ones have one step, medium two and long three or one that takes long.
/// Pay follows the effort: $60-90, $110-160 and $200-260.
export const ERRANDS: Errand[] = [
  {
    id: 'marta_desayuno', neighbour: 'marta', title: 'Con la barriga llena', length: 'short', pay: 60,
    asks: 'Nadie rinde con el estómago vacío. Cómprese algo de comer en cualquier tienda y siga con su día; ya me enteraré.',
    thanks: 'Eso es. Un cuerpo alimentado piensa mejor.',
    steps: [{ kind: 'food_bought', amount: 1, label: 'Compra algo de comer' }],
  },
  {
    id: 'marta_cajas', neighbour: 'marta', title: 'Estantes flacos', length: 'medium', pay: 130,
    asks: 'El fin de semana se llena el súper y mis estantes ya se ven flacos. Prepare cuatro cajas en el almacén y que alguien las lleve a una tienda.',
    thanks: 'Los estantes respiran otra vez. Eso es un favor de los buenos.',
    steps: [
      { kind: 'packing', amount: 4, label: 'Prepara 4 cajas de comida', place: AT.warehouse },
      { kind: 'freight', amount: 1, label: 'Lleva comida a una tienda', place: AT.warehouse },
    ],
  },
  {
    id: 'marta_lluvia', neighbour: 'marta', title: 'Sopa de aguacero', length: 'medium', pay: 150,
    asks: 'Con la lluvia todo el mundo quiere algo caliente y yo ando corta de manos. Compre algo de comer mientras llueve y, después, lleve comida a una tienda.',
    thanks: 'Algo caliente y los estantes llenos: así se aprovecha un día de lluvia.',
    steps: [
      { kind: 'food_bought', amount: 1, label: 'Compra comida con lluvia', when: 'rain' },
      { kind: 'freight', amount: 1, label: 'Lleva comida a una tienda', place: AT.warehouse },
    ],
  },
  {
    id: 'marta_nevera', neighbour: 'marta', title: 'La nevera vacía', length: 'long', pay: 210,
    asks: 'Mi nevera quedó pelada y esta semana no me da para ir al mercado. Pesque tres peces, véndalos en una tienda de las 24 horas y, para que quede redondo, lleve comida a un súper.',
    thanks: 'Pescado, tienda y camión: qué cadena tan bonita. Esta noche cenamos todos.',
    steps: [
      { kind: 'fish', amount: 3, label: 'Pesca 3 peces', place: AT.pier },
      { kind: 'fish_sold', amount: 3, label: 'Véndelos en una tienda' },
      { kind: 'freight', amount: 1, label: 'Lleva comida a una tienda', place: AT.warehouse },
    ],
  },

  {
    id: 'chucho_primero', neighbour: 'chucho', title: 'Uno para ya', length: 'short', pay: 70,
    asks: 'Se me juntó el trabajo: hay un paquete esperando y ninguna moto libre. Llévelo usted y yo me encargo del papeleo.',
    thanks: 'Entregado y sin rasguños. Así se hace.',
    steps: [{ kind: 'delivery', amount: 1, label: 'Reparte un paquete', place: AT.depot }],
  },
  {
    id: 'chucho_tres', neighbour: 'chucho', title: 'Tres direcciones', length: 'medium', pay: 130,
    asks: 'Hoy la lista está larga: tres paquetes, tres direcciones. No le pido que corra, solo que no se pierda.',
    thanks: 'Tres de tres. Le ofrecería un puesto, pero no tengo.',
    steps: [{ kind: 'delivery', amount: 3, label: 'Reparte 3 paquetes', place: AT.depot }],
  },
  {
    id: 'chucho_gasolina', neighbour: 'chucho', title: 'Tanque lleno', length: 'medium', pay: 120, minLevel: 3,
    asks: 'Mi truco para que no me dejen tirado: tanque lleno antes de salir. Eche gasolina a su vehículo y, después, haga un reparto.',
    thanks: 'Tanque lleno y paquete en destino. Así se trabaja sin sustos.',
    steps: [
      { kind: 'refuel', amount: 1, label: 'Llena el tanque', place: AT.fuel },
      { kind: 'delivery', amount: 1, label: 'Reparte un paquete', place: AT.depot },
    ],
  },
  {
    id: 'chucho_maraton', neighbour: 'chucho', title: 'La ruta que nadie quiere', length: 'long', pay: 230,
    asks: 'Hay una ruta que nadie quiere: cinco entregas seguidas y sin parar a charlar. Si la hace, le debo una buena.',
    thanks: 'Cinco de cinco. A este paso me quita el puesto.',
    steps: [{ kind: 'delivery', amount: 5, label: 'Reparte 5 paquetes', place: AT.depot }],
  },
  {
    id: 'chucho_puntual', neighbour: 'chucho', title: 'Cliente exigente', length: 'long', pay: 260, minLevel: 5, clean: true,
    asks: 'Un cliente exigente: cuatro paquetes y ninguno puede llegar tarde. Si se vence uno, empieza de cero. ¿Le entra?',
    thanks: 'Cuatro a tiempo. Ese cliente ya no tiene de qué quejarse.',
    steps: [{ kind: 'delivery', amount: 4, label: 'Reparte 4, ninguno tarde', place: AT.depot }],
  },

  {
    id: 'aurelio_cena', neighbour: 'aurelio', title: 'Pescado para la cena', length: 'short', pay: 80,
    asks: 'Esta noche cenamos pescado... si usted me echa una mano. Dos piezas, nada del otro mundo.',
    thanks: 'Con eso hay para dos platos y una buena sobremesa.',
    steps: [{ kind: 'fish', amount: 2, label: 'Pesca 2 peces', place: AT.pier }],
  },
  {
    id: 'aurelio_madrugada', neighbour: 'aurelio', title: 'Los de la noche', length: 'medium', pay: 150,
    asks: 'De noche el agua cambia y pican los tímidos. Pesque tres cuando oscurezca; los de día no valen para esto.',
    thanks: 'La noche le da lo suyo a quien la espera.',
    steps: [{ kind: 'fish', amount: 3, label: 'Pesca 3 peces de noche', place: AT.pier, when: 'night' }],
  },
  {
    id: 'aurelio_lluvia', neighbour: 'aurelio', title: 'Cuando llueve, pica', length: 'medium', pay: 150,
    asks: 'Con la lluvia encima los peces no se lo esperan. Pesque tres bajo el agua y venda dos para pagar la leña.',
    thanks: 'Mojado pero con la red llena. Así debe ser.',
    steps: [
      { kind: 'fish', amount: 3, label: 'Pesca 3 peces con lluvia', place: AT.pier, when: 'rain' },
      { kind: 'fish_sold', amount: 2, label: 'Vende 2 pescados' },
    ],
  },
  {
    id: 'aurelio_mercado', neighbour: 'aurelio', title: 'Del anzuelo al plato', length: 'long', pay: 220,
    asks: 'Hay que ver el recorrido completo: pescar, vender y comprar lo que se come. Así se entiende lo que vale cada cosa.',
    thanks: 'Ya sabe lo que cuesta cada bocado. Eso no se enseña, se vive.',
    steps: [
      { kind: 'fish', amount: 5, label: 'Pesca 5 peces', place: AT.pier },
      { kind: 'fish_sold', amount: 5, label: 'Vende 5 pescados' },
      { kind: 'food_bought', amount: 1, label: 'Compra algo de comer' },
    ],
  },
  {
    id: 'aurelio_tormenta', neighbour: 'aurelio', title: 'El cielo gris del abuelo', length: 'long', pay: 260, minLevel: 5,
    asks: 'Mi abuelo decía que los mejores peces salen con el cielo gris. Pesque cuatro con lluvia, véndalos y lleve comida a un súper: que el pueblo coma de lo suyo.',
    thanks: 'Mi abuelo sonreiría. Y casi nunca sonreía.',
    steps: [
      { kind: 'fish', amount: 4, label: 'Pesca 4 peces con lluvia', place: AT.pier, when: 'rain' },
      { kind: 'fish_sold', amount: 4, label: 'Vende 4 pescados' },
      { kind: 'freight', amount: 1, label: 'Lleva comida a una tienda', place: AT.warehouse },
    ],
  },

  {
    id: 'yesenia_cajas', neighbour: 'yesenia', title: 'Pedido incompleto', length: 'short', pay: 70,
    asks: 'Faltan tres cajas para cerrar el pedido. Con las manos que usted tiene, lo saca en un rato.',
    thanks: 'Pedido completo. Gracias, de verdad.',
    steps: [{ kind: 'packing', amount: 3, label: 'Prepara 3 cajas de comida', place: AT.warehouse }],
  },
  {
    id: 'yesenia_turno', neighbour: 'yesenia', title: 'Medio turno', length: 'medium', pay: 140,
    asks: 'Medio turno de cajas: seis. Sin prisa, pero sin pausas largas.',
    thanks: 'Seis cajas y ni una queja. Pocas personas hacen eso.',
    steps: [{ kind: 'packing', amount: 6, label: 'Prepara 6 cajas de comida', place: AT.warehouse }],
  },
  {
    id: 'yesenia_taller', neighbour: 'yesenia', title: 'Mantenimiento', length: 'medium', pay: 120, minLevel: 3,
    asks: 'Aquí un vehículo averiado es plata perdida. Pase por el taller con el suyo y después me ayuda con tres cajas.',
    thanks: 'Vehículo a punto y almacén al día: hoy todo rueda.',
    steps: [
      { kind: 'repair', amount: 1, label: 'Repara tu vehículo', place: AT.workshop },
      { kind: 'packing', amount: 3, label: 'Prepara 3 cajas de comida', place: AT.warehouse },
    ],
  },
  {
    id: 'yesenia_ruta', neighbour: 'yesenia', title: 'De la caja al plato', length: 'long', pay: 240,
    asks: 'Quiero que vea la cadena completa: arme cinco cajas, lleve el camión a una tienda y compre allí algo de comer. Así sabe a qué sabe su trabajo.',
    thanks: 'Ahora sí sabe para qué son las cajas. Eso cambia cómo se trabaja.',
    steps: [
      { kind: 'packing', amount: 5, label: 'Prepara 5 cajas de comida', place: AT.warehouse },
      { kind: 'freight', amount: 1, label: 'Lleva comida a una tienda', place: AT.warehouse },
      { kind: 'food_bought', amount: 1, label: 'Compra algo de comer' },
    ],
  },
  {
    id: 'yesenia_noche', neighbour: 'yesenia', title: 'Turno de madrugada', length: 'long', pay: 250, minLevel: 5,
    asks: 'La carga nocturna paga distinto porque casi nadie la quiere. Cinco cajas y un camión, los dos de noche.',
    thanks: 'Madrugada cumplida. El almacén le debe una.',
    steps: [
      { kind: 'packing', amount: 5, label: 'Prepara 5 cajas de noche', place: AT.warehouse, when: 'night' },
      { kind: 'freight', amount: 1, label: 'Lleva comida de noche', place: AT.warehouse, when: 'night' },
    ],
  },

  {
    id: 'ivan_presentable', neighbour: 'ivan', title: 'Presentable', length: 'short', pay: 90,
    asks: 'La primera impresión se arma con lo que uno lleva puesto. Estrene ropa en una tienda y verá cómo cambia el paso.',
    thanks: 'Se nota el cambio. Ahora sí parece de aquí.',
    steps: [{ kind: 'clothes', amount: 1, label: 'Estrena ropa en una tienda' }],
  },
  {
    id: 'ivan_ahorro', neighbour: 'ivan', title: 'Lo que se gana', length: 'medium', pay: 120,
    asks: 'Pruebe un ejercicio: pesque dos peces y véndalos. Luego me cuenta si el precio le pareció justo.',
    thanks: 'Entre lo que cuesta y lo que paga hay una lección. Se llama experiencia.',
    steps: [
      { kind: 'fish', amount: 2, label: 'Pesca 2 peces', place: AT.pier },
      { kind: 'fish_sold', amount: 2, label: 'Vende 2 pescados' },
    ],
  },
  {
    id: 'ivan_oficios', neighbour: 'ivan', title: 'Un poco de todo', length: 'long', pay: 200,
    asks: 'Antes de elegir un oficio hay que probar varios: haga un reparto, prepare dos cajas y pesque un pez.',
    thanks: 'Ya conoce tres oficios. Ahora elija, o quédese con los tres.',
    steps: [
      { kind: 'delivery', amount: 1, label: 'Reparte un paquete', place: AT.depot },
      { kind: 'packing', amount: 2, label: 'Prepara 2 cajas de comida', place: AT.warehouse },
      { kind: 'fish', amount: 1, label: 'Pesca un pez', place: AT.pier },
    ],
  },
  {
    id: 'ivan_examen', neighbour: 'ivan', title: 'Examen sin errores', length: 'long', pay: 250, minLevel: 5, clean: true,
    asks: 'Un examen práctico: tres entregas sin que se venza ninguna y un camión a una tienda. Si se vence un paquete, empieza de nuevo.',
    thanks: 'Sin una sola mancha en el expediente. Aprobó.',
    steps: [
      { kind: 'delivery', amount: 3, label: 'Reparte 3, ninguno tarde', place: AT.depot },
      { kind: 'freight', amount: 1, label: 'Lleva comida a una tienda', place: AT.warehouse },
    ],
  },
];

export const errandOf = (id: string) => ERRANDS.find((e) => e.id === id);

/// What a fact tells the fold. Facts from before the hour and weather were noted have neither.
export interface FactRow {
  kind: FactKind;
  amount: number;
  night: boolean | null;
  weather: string | null;
}

export interface Advance {
  /// Steps finished.
  step: number;
  /// Of the current one.
  got: number;
  done: boolean;
}

const counts = (fact: FactRow, when: Condition | undefined) =>
  when === undefined || (when === 'night' ? fact.night === true : fact.weather === 'rain');

/// Where a person stands in an errand: the day's facts, in the order they happened,
/// through the steps in order. A fact never counts for two steps, and what it
/// brings beyond the step's amount is lost.
export function advance(errand: Errand, facts: FactRow[]): Advance {
  let step = 0;
  let got = 0;
  for (const fact of facts) {
    if (step >= errand.steps.length) break;
    if (errand.clean && fact.kind === 'parcel_late') {
      step = 0;
      got = 0;
      continue;
    }
    const wanted = errand.steps[step];
    if (fact.kind !== wanted.kind || !counts(fact, wanted.when)) continue;
    got += fact.amount;
    if (got >= wanted.amount) {
      step++;
      got = 0;
    }
  }
  return { step, got, done: step >= errand.steps.length };
}

/// Share of the errand done, 0 to 100, for the bar of a card.
export function percentDone(errand: Errand, { step, got, done }: Advance): number {
  if (done) return 100;
  const total = errand.steps.reduce((sum, s) => sum + s.amount, 0);
  const before = errand.steps.slice(0, step).reduce((sum, s) => sum + s.amount, 0);
  return Math.floor(((before + got) * 100) / total);
}

export const MAX_ERRAND_PICKS = 3;

/// Three errands from three different neighbours, one long, one medium and one
/// short, the same all day for the same person. Level opens the harder ones.
export function errandsFor(characterId: string, day: string, level: number, can: Eligibility = EVERYTHING): Errand[] {
  const seed = createHash('sha256').update(`errands:${characterId}:${day}`).digest();
  const neighbours = [...new Set(ERRANDS.map((e) => e.neighbour))];
  for (let i = neighbours.length - 1; i > 0; i--) {
    const j = seed[i] % (i + 1);
    [neighbours[i], neighbours[j]] = [neighbours[j], neighbours[i]];
  }
  const chosen: Errand[] = [];
  for (const [n, length] of (['long', 'medium', 'short'] as Length[]).entries()) {
    for (const neighbour of neighbours.filter((id) => !chosen.some((e) => e.neighbour === id))) {
      const options = ERRANDS.filter((e) => e.neighbour === neighbour && e.length === length && (e.minLevel ?? 1) <= level && needsOf(e).every((n) => can[n]));
      if (!options.length) continue;
      chosen.push(options[seed[8 + n] % options.length]);
      break;
    }
  }
  return chosen;
}

/// Days of the calendar as a number, to count how many passed between two.
export const dayNumber = (day: string) => Math.floor(Date.parse(`${day}T00:00:00Z`) / 86_400_000);

/// The streak once they finish their first errand of `today`: one more day when
/// they came yesterday, half of it (rounded down) plus today when they missed days.
export function streakAfter(days: number, lastDay: string | null, today: string): number {
  if (lastDay === null) return 1;
  const gap = dayNumber(today) - dayNumber(lastDay);
  if (gap <= 0) return days;
  return gap === 1 ? days + 1 : Math.floor(days / 2) + 1;
}

/// What the board shows before they have done anything today.
export function streakShown(days: number, lastDay: string | null, today: string): number {
  if (lastDay === null) return 0;
  return dayNumber(today) - dayNumber(lastDay) > 1 ? Math.floor(days / 2) : days;
}

export const STREAK_STEP_PERCENT = 10;
export const STREAK_MAX_PERCENT = 50;

/// +10 % per day of streak after the first, up to +50 %.
export const streakPercent = (days: number) => Math.min(STREAK_MAX_PERCENT, STREAK_STEP_PERCENT * Math.max(0, days - 1));

export const payWithStreak = (base: number, days: number) => Math.round((base * (100 + streakPercent(days))) / 100);

/// Where the person has to go for the step they are on, if it is a fixed place.
export const placeOf = (errand: Errand, { step }: Advance): Place | undefined => errand.steps[step]?.place;
