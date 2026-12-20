/// Errands of the neighbours, with no database or game: what they ask, how far a
/// person is along (counted from facts, in order) and what each day brings.
import { createHash } from 'crypto';
import type { FactKind } from '../facts/facts';
import { FISHING_SPOT, Point } from '../jobs/job.rules';
import type { NeighbourId } from '../neighbours/neighbours.rules';
import { PLACES, PlaceKind } from '../vehicles/vehicle.rules';
import { HOME } from '../work/work.rules';

export type Length = 'short' | 'medium' | 'long';
export type Condition = 'night' | 'rain';

const FUEL = PLACES.find((p) => p.kind === PlaceKind.FUEL)!;
const WORKSHOP = PLACES.find((p) => p.kind === PlaceKind.WORKSHOP)!;

export interface Place {
  name: string;
  position: Point;
}

const AT = {
  centre: { name: HOME.name, position: { x: HOME.x, y: HOME.y, z: HOME.z } },
  pier: { name: 'Muelle de pesca', position: FISHING_SPOT },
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
    id: 'marta_cajas', neighbour: 'marta', title: 'La acera del súper', length: 'medium', pay: 130,
    asks: 'Los contenedores de mi calle ya no cierran y eso espanta a cualquiera. Haga una ruta de basura y, cuando vuelva, cómprese algo de comer.',
    thanks: 'La acera brilla y usted comió. Eso es un favor de los buenos.',
    steps: [
      { kind: 'garbage', amount: 1, label: 'Haz 1 ruta de basura', place: AT.centre },
      { kind: 'food_bought', amount: 1, label: 'Compra algo de comer' },
    ],
  },
  {
    id: 'marta_lluvia', neighbour: 'marta', title: 'Sopa de aguacero', length: 'medium', pay: 150,
    asks: 'Con la lluvia nadie quiere caminar. Compre algo de comer mientras llueve y, después, haga una ruta de autobús: la gente se lo va a agradecer.',
    thanks: 'Usted con la barriga llena y la gente en su casa: así se aprovecha un día de lluvia.',
    steps: [
      { kind: 'food_bought', amount: 1, label: 'Compra comida con lluvia', when: 'rain' },
      { kind: 'bus', amount: 1, label: 'Haz 1 ruta de autobús', place: AT.centre },
    ],
  },
  {
    id: 'marta_nevera', neighbour: 'marta', title: 'La nevera vacía', length: 'long', pay: 210,
    asks: 'Mi nevera quedó pelada y esta semana no me da para ir al mercado. Pesque tres peces, véndalos en una tienda de las 24 horas y, para que quede redondo, haga un viaje de camión.',
    thanks: 'Pescado, tienda y camión: qué bonito se mueve todo. Esta noche cenamos.',
    steps: [
      { kind: 'fish', amount: 3, label: 'Pesca 3 peces', place: AT.pier },
      { kind: 'fish_sold', amount: 3, label: 'Véndelos en una tienda' },
      { kind: 'truck', amount: 1, label: 'Haz 1 viaje de camión', place: AT.centre },
    ],
  },

  {
    id: 'chucho_primero', neighbour: 'chucho', title: 'Uno para ya', length: 'short', pay: 70,
    asks: 'Se me juntó el trabajo: hay una carga esperando y ningún chofer libre. Llévela usted y yo me encargo del papeleo.',
    thanks: 'Entregada y sin rasguños. Así se hace.',
    steps: [{ kind: 'truck', amount: 1, label: 'Haz 1 viaje de camión', place: AT.centre }],
  },
  {
    id: 'chucho_tres', neighbour: 'chucho', title: 'Doble viaje', length: 'medium', pay: 130,
    asks: 'Hoy la lista está larga: dos cargas y un solo camión. No le pido que corra, solo que no se pierda.',
    thanks: 'Dos de dos. Le ofrecería un puesto, pero no tengo.',
    steps: [{ kind: 'truck', amount: 2, label: 'Haz 2 viajes de camión', place: AT.centre }],
  },
  {
    id: 'chucho_gasolina', neighbour: 'chucho', title: 'Tanque lleno', length: 'medium', pay: 120, minLevel: 3,
    asks: 'Mi truco para que no me dejen tirado: tanque lleno antes de salir. Eche gasolina a su vehículo y, después, haga un viaje de camión.',
    thanks: 'Tanque lleno y carga en destino. Así se trabaja sin sustos.',
    steps: [
      { kind: 'refuel', amount: 1, label: 'Llena el tanque', place: AT.fuel },
      { kind: 'truck', amount: 1, label: 'Haz 1 viaje de camión', place: AT.centre },
    ],
  },
  {
    id: 'chucho_maraton', neighbour: 'chucho', title: 'La ruta que nadie quiere', length: 'long', pay: 230,
    asks: 'Hay tres viajes que nadie quiere: largos y sin con quién charlar. Si los hace, o consigue compañía, le debo una buena.',
    thanks: 'Tres de tres. A este paso me quita el puesto.',
    steps: [{ kind: 'truck', amount: 3, label: 'Haz 3 viajes de camión', place: AT.centre }],
  },
  {
    id: 'chucho_puntual', neighbour: 'chucho', title: 'Carretera de noche', length: 'long', pay: 260, minLevel: 5,
    asks: 'De noche la carretera está vacía y los clientes pagan mejor. Dos viajes de camión antes de que amanezca. ¿Le entra?',
    thanks: 'Dos cargas a oscuras y ni una queja. Ese cliente ya no tiene qué decir.',
    steps: [{ kind: 'truck', amount: 2, label: 'Haz 2 de camión, de noche', place: AT.centre, when: 'night' }],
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
    asks: 'Mi abuelo decía que los mejores peces salen con el cielo gris. Pesque cuatro con lluvia, véndalos y haga un viaje de camión: él también manejaba uno.',
    thanks: 'Mi abuelo sonreiría. Y casi nunca sonreía.',
    steps: [
      { kind: 'fish', amount: 4, label: 'Pesca 4 peces con lluvia', place: AT.pier, when: 'rain' },
      { kind: 'fish_sold', amount: 4, label: 'Vende 4 pescados' },
      { kind: 'truck', amount: 1, label: 'Haz 1 viaje de camión', place: AT.centre },
    ],
  },

  {
    id: 'yesenia_cajas', neighbour: 'yesenia', title: 'Contenedores llenos', length: 'short', pay: 70,
    asks: 'Los contenedores están a reventar y me falta una persona. Con las manos que usted tiene, lo saca en un rato.',
    thanks: 'Calles limpias. Gracias, de verdad.',
    steps: [{ kind: 'garbage', amount: 1, label: 'Haz 1 ruta de basura', place: AT.centre }],
  },
  {
    id: 'yesenia_turno', neighbour: 'yesenia', title: 'Turno partido', length: 'medium', pay: 140,
    asks: 'Turno partido: primero la basura y después el autobús. Sin prisa, pero sin pausas largas.',
    thanks: 'Dos rutas y ni una queja. Pocas personas hacen eso.',
    steps: [
      { kind: 'garbage', amount: 1, label: 'Haz 1 ruta de basura', place: AT.centre },
      { kind: 'bus', amount: 1, label: 'Haz 1 ruta de autobús', place: AT.centre },
    ],
  },
  {
    id: 'yesenia_taller', neighbour: 'yesenia', title: 'Mantenimiento', length: 'medium', pay: 120, minLevel: 3,
    asks: 'Aquí un vehículo averiado es plata perdida. Pase por el taller con el suyo y después me ayuda con una ruta de basura.',
    thanks: 'Vehículo a punto y calles al día: hoy todo rueda.',
    steps: [
      { kind: 'repair', amount: 1, label: 'Repara tu vehículo', place: AT.workshop },
      { kind: 'garbage', amount: 1, label: 'Haz 1 ruta de basura', place: AT.centre },
    ],
  },
  {
    id: 'yesenia_ruta', neighbour: 'yesenia', title: 'Los tres volantes', length: 'long', pay: 240,
    asks: 'Quiero que conozca toda la cochera: una ruta de basura, una de autobús y un viaje de camión. Así sabe lo que pesa cada volante.',
    thanks: 'Ahora sí conoce la cochera. Eso cambia cómo se trabaja.',
    steps: [
      { kind: 'garbage', amount: 1, label: 'Haz 1 ruta de basura', place: AT.centre },
      { kind: 'bus', amount: 1, label: 'Haz 1 ruta de autobús', place: AT.centre },
      { kind: 'truck', amount: 1, label: 'Haz 1 viaje de camión', place: AT.centre },
    ],
  },
  {
    id: 'yesenia_noche', neighbour: 'yesenia', title: 'Turno de madrugada', length: 'long', pay: 250, minLevel: 5,
    asks: 'La basura se recoge mejor de noche, pero casi nadie la quiere. Dos rutas a oscuras, y mejor si van varias personas.',
    thanks: 'Madrugada cumplida. La cochera le debe una.',
    steps: [{ kind: 'garbage', amount: 2, label: 'Haz 2 de basura, de noche', place: AT.centre, when: 'night' }],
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
    asks: 'Antes de elegir un oficio hay que probar varios: una ruta de basura, una de autobús y un pez.',
    thanks: 'Ya conoce tres oficios. Ahora elija, o quédese con los tres.',
    steps: [
      { kind: 'garbage', amount: 1, label: 'Haz 1 ruta de basura', place: AT.centre },
      { kind: 'bus', amount: 1, label: 'Haz 1 ruta de autobús', place: AT.centre },
      { kind: 'fish', amount: 1, label: 'Pesca un pez', place: AT.pier },
    ],
  },
  {
    id: 'ivan_examen', neighbour: 'ivan', title: 'Examen de conducir', length: 'long', pay: 250, minLevel: 5,
    asks: 'Un examen práctico: dos rutas de autobús y un viaje de camión. Aquí no se copia, pero ir en equipo sí vale.',
    thanks: 'Sin una sola mancha en el expediente. Aprobó.',
    steps: [
      { kind: 'bus', amount: 2, label: 'Haz 2 rutas de autobús', place: AT.centre },
      { kind: 'truck', amount: 1, label: 'Haz 1 viaje de camión', place: AT.centre },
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
