/// The five people of the city who ask for favours: where they stand and what
/// they say. Their errands are in errands/errands.rules.ts. No database or game.
import { createHash } from 'crypto';
import { placed } from '../common/test-airport';
import type { Point } from '../jobs/job.rules';
import type { Weather } from '../world/clock.rules';

export type NeighbourId = 'marta' | 'chucho' | 'aurelio' | 'yesenia' | 'ivan';

export interface Neighbour {
  id: NeighbourId;
  name: string;
  /// The game's ped model. Not checked against a client.
  skin: number;
  position: Point;
  angle: number;
  /// A posture of the game's animations, held while they wait.
  pose: { library: string; name: string };
  /// Where they are, for the board.
  place: string;
}

/// Next to places that already exist, at heights already used in the repository.
/// Nobody within TALK_REACH (what the game uses) of a door: F would talk instead of going in.
/// To check on a client: that nobody stands inside a wall, a bench or a cone.
export const NEIGHBOURS: Neighbour[] = [
  {
    id: 'marta', name: 'Doña Marta', skin: 10, place: 'Súper del Aeropuerto',
    position: { x: 1663.5, y: -2328.0, z: 13.54 }, angle: 0, pose: { library: 'DEALER', name: 'DEALER_IDLE' },
  },
  {
    id: 'chucho', name: 'Chucho', skin: 29, place: 'Central de reparto',
    position: { x: 1626.0, y: -2321.0, z: 13.5 }, angle: 90, pose: { library: 'GANGS', name: 'leanIDLE' },
  },
  {
    id: 'aurelio', name: 'Don Aurelio', skin: 200, place: 'Muelle de pesca',
    position: placed({ x: 372.5, y: -2067.5, z: 7.8 }, { x: 1598.5, y: -2332.0, z: 13.55 }), angle: placed(270, 0), pose: { library: 'PED', name: 'Idlestance_old' },
  },
  {
    id: 'yesenia', name: 'Yesenia', skin: 56, place: 'Almacén de alimentos',
    position: placed({ x: 2789.0, y: -2415.0, z: 13.6 }, { x: 1610.0, y: -2330.0, z: 13.55 }), angle: placed(270, 0), pose: { library: 'COP_AMBIENT', name: 'Coplook_loop' },
  },
  {
    id: 'ivan', name: 'Profe Iván', skin: 240, place: 'Punto de llegada',
    position: { x: 1633.0, y: -2322.5, z: 13.5 }, angle: 0, pose: { library: 'COP_AMBIENT', name: 'Coplook_think' },
  },
];

export const TALK_REACH = 2;

export const neighbourOf = (id: string) => NEIGHBOURS.find((n) => n.id === id);

export interface Moment {
  hour: number;
  night: boolean;
  weather: Weather;
  /// Errands of theirs the person has finished, ever.
  helped: number;
  /// Picks among the variants: the same person at the same hour hears the same thing.
  seed: string;
}

type Voice = {
  morning: string[];
  afternoon: string[];
  evening: string[];
  night: string[];
  rain: string[];
  fog: string[];
  first: string[];
  returning: string[];
  veteran: string[];
};

const VOICES: Record<NeighbourId, Voice> = {
  marta: {
    morning: ['Buenos días, corazón. El café ya está y el pan todavía tibio.', 'Madrugó, ¿eh? Aquí se abre con la luz.'],
    afternoon: ['Buenas tardes, mi vida. Se acabó el almuerzo y empezó la merienda.', 'Pase, pase, que la tienda no muerde.'],
    evening: ['Ya va cayendo la tarde... ¿qué le trae por aquí?', 'Buenas noches se les dice a estas horas, ¿no? Qué bueno verle.'],
    night: ['A estas horas solo andan los que trabajan y los que no tienen sueño. ¿Cuál es usted?', 'La tienda cierra tarde, pero mis huesos ya no.'],
    rain: ['Con este aguacero hasta los gatos se quedan en casa. Entre, no se moje.', 'Escuche cómo cae. Yo me quedo con el techo de zinc, que suena bonito.'],
    fog: ['Hay una niebla que no deja ver ni la esquina. Vaya despacio, ¿sí?'],
    first: ['No le conocía. Soy Marta, la del súper; si algo falta, me lo dice.'],
    returning: ['Otra vez por aquí, qué gusto. Ya le cuento entre los de confianza.', 'Fue usted quien me ayudó la última vez, ¿verdad? Eso no se me olvida.'],
    veteran: ['Con usted ya ni pregunto: pasa y se sirve. Me ha sacado de más apuros que el banco.', 'Mi vida, entre todas las ayudas, la suya es la que más he agradecido.'],
  },
  chucho: {
    morning: ['¡Pilas, que ya salió el sol y los paquetes no se reparten solos!', 'Buenas, parce. Madrugar paga, o eso me dicen.'],
    afternoon: ['Tarde movida, ¿no? Aquí no para el trajín.', 'Quiubo. Justo a tiempo: el reloj me va ganando.'],
    evening: ['Ya casi cierro, pero siempre cabe un paquete más.', 'Se hizo tarde y todavía quedan direcciones. Así es esto.'],
    night: ['De noche las calles son más rápidas, el que lo sabe lo sabe.', '¿Turno de noche? Respeto. Aquí también dormimos poco.'],
    rain: ['Con lluvia las motos resbalan y los clientes se enojan. Tranquilidad, ¿sí?', 'Que llueva no es excusa, pero sí es dolor de cabeza.'],
    fog: ['Se ve menos que en un túnel. Ojo con los semáforos, parce.'],
    first: ['¿Primera vez por aquí? Soy Chucho, el de la central. Pregunte lo que sea, menos cuánto gano.'],
    returning: ['Otra vez usted. Eso es buena señal: o necesita plata o le gusta el riesgo.', 'De una. Ya sabe cómo es esto, no le explico.'],
    veteran: ['Uy, qué leyenda. Si fuera por mí, le daría las llaves de la central.', 'Con usted en la ruta duermo tranquilo. Eso vale más que la propina.'],
  },
  aurelio: {
    morning: ['El agua está quieta y el sol sale. Buen momento, joven.', 'Madrugar es la mitad de pescar.'],
    afternoon: ['A esta hora los peces duermen la siesta. Yo también, a ratos.', 'Siéntese un rato, que el mar no se va a ningún lado.'],
    evening: ['Se pone bonito el muelle al atardecer, ¿no cree?', 'Cuando el sol baja, el pez sube. Es lo que dicen.'],
    night: ['De noche pican los tímidos. Paciencia y una buena linterna.', 'El muelle de noche habla bajito. Hay que saber escucharlo.'],
    rain: ['Llueve y yo aquí. La caña no se oxida, el que se oxida es uno.', 'Con la lluvia el agua se mueve distinto. Algo traerá.'],
    fog: ['La niebla se come el horizonte. No se acerque al borde sin mirar.'],
    first: ['Aurelio, a sus órdenes. Treinta años en este muelle y todavía no sé de qué lado pica.'],
    returning: ['Ya le reconozco el modo de agarrar la caña. Lo hace mejor cada vez.', 'Otra vez por aquí. El agua siempre devuelve a los que le caen bien.'],
    veteran: ['Con usted al lado hasta me dan ganas de pescar. Y eso que ya no pesco.', 'A usted le diría dónde esconde las buenas el mar, pero se las sabe de sobra.'],
  },
  yesenia: {
    morning: ['Buenos días. Las cajas no se arman solas.', 'Temprano, bien. El almacén abre y la fila no espera.'],
    afternoon: ['Buenas tardes. Hoy ando con el inventario al límite.', 'Justo cuando pensaba en una ayuda. Hable.'],
    evening: ['Quedan dos horas de turno y ya sé qué falta.', 'Se acerca el cierre. ¿Viene a trabajar o a preguntar?'],
    night: ['Turno de noche: menos ruido, mismo trabajo.', 'A esta hora solo hay luces y carretillas. Ya, qué necesita.'],
    rain: ['Con lluvia la carga se moja y el reloj sigue corriendo. Se agradece cualquier mano.', 'Cierre las puertas, que entra el agua.'],
    fog: ['Los camiones llegan tarde con esta niebla. Todo se retrasa, menos mi lista.'],
    first: ['Yesenia, encargada del almacén. Aquí se trabaja y se agradece.'],
    returning: ['Qué bueno, alguien que aparece sin hacerse rogar.', 'Usted sí cumple. Eso ya no es común.'],
    veteran: ['Con usted y dos como usted, cerraba el mes sin quejas.', 'Casi me da pena asignarle más cosas. Casi.'],
  },
  ivan: {
    morning: ['Buenos días. Un día nuevo y toda la ciudad por aprender.', 'Qué bien verle tan temprano: así se empieza.'],
    afternoon: ['Buenas tardes. ¿Cómo va la ciudad, o cómo va usted en la ciudad?', 'Justo repasaba qué necesita saber alguien al llegar.'],
    evening: ['Cae la tarde: buen momento para ver lo que se hizo hoy.', 'Hay que aprender también a parar. Buenas noches, casi.'],
    night: ['De noche se aprende distinto. Todo se ve más simple.', 'De noche se estudia mejor: no hay tráfico en la cabeza.'],
    rain: ['Llueve. Excelente excusa para ordenar ideas, pero no para quedarse quieto.', 'Un paraguas no sirve de nada si no se sale a mojar el plan.'],
    fog: ['La niebla enseña paciencia, que es la única materia que no tiene examen.'],
    first: ['Soy el profe Iván. No doy notas, pero sí consejos: empiece por lo pequeño.'],
    returning: ['Qué gusto. Ya le va tomando el pulso a la ciudad, se nota.', 'Otra vez. La constancia es lo único que no se enseña, se practica.'],
    veteran: ['Ya no podría enseñarle mucho. Lo mío ahora es escuchar lo que usted ha visto.', 'Con su experiencia, seguro me pone a mí en el pupitre.'],
  },
};

const pick = <T>(list: T[], seed: string, salt: string): T => {
  const n = createHash('sha256').update(`${seed}:${salt}`).digest().readUInt32BE(0);
  return list[n % list.length];
};

const partOfDay = (hour: number): 'morning' | 'afternoon' | 'evening' | 'night' => {
  if (hour >= 6 && hour < 12) return 'morning';
  if (hour >= 12 && hour < 19) return 'afternoon';
  if (hour >= 19 && hour < 22) return 'evening';
  return 'night';
};

/// What a neighbour says on seeing someone: how the day is, what the sky does and
/// whether they have helped before. One to three lines, varying from one meeting to the next.
export function greetings(neighbour: NeighbourId, moment: Moment): string[] {
  const voice = VOICES[neighbour];
  const lines = [pick(voice[partOfDay(moment.hour)], moment.seed, 'time')];
  if (moment.weather === 'rain') lines.push(pick(voice.rain, moment.seed, 'sky'));
  else if (moment.weather === 'fog') lines.push(pick(voice.fog, moment.seed, 'sky'));
  const history = moment.helped === 0 ? voice.first : moment.helped < 5 ? voice.returning : voice.veteran;
  lines.push(pick(history, moment.seed, 'history'));
  return lines;
}

/// Every line a neighbour may say as a greeting, for tests of length and tone.
export const allGreetings = (id: NeighbourId): string[] => Object.values(VOICES[id]).flat();
