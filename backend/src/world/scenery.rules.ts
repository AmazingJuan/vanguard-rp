/// Reads map files: the CreateObject-style lines that map editors export. No disk here.

export const SCENERY_STAFF_LEVEL = 2;
export const LIMITS = { objects: 40_000, labels: 4_000, pickups: 1_500 };

const MIN_MODEL = 321;
const MAX_MODEL = 19_999;
const MAX_COORDINATE = 20_000;
const MAX_STREAM_DISTANCE = 2_000;
const MAX_LABEL_DISTANCE = 300;
const MAX_LABEL_LENGTH = 256;
/// What the streamer of SA-MP servers assumes, so existing maps look the same.
const OBJECT_STREAM_DISTANCE = 300;

interface Vector {
  x: number;
  y: number;
  z: number;
}

export interface SceneryObject {
  model: number;
  position: Vector;
  rotation: Vector;
  interior: number;
  virtualWorld: number;
  streamDistance: number;
  drawDistance: number;
}

export interface SceneryLabel {
  text: string;
  colour: number;
  position: Vector;
  interior: number;
  virtualWorld: number;
  drawDistance: number;
  testLos: boolean;
}

export interface SceneryPickup {
  model: number;
  type: number;
  position: Vector;
  virtualWorld: number;
}

export interface Scenery {
  objects: SceneryObject[];
  labels: SceneryLabel[];
  pickups: SceneryPickup[];
}

export const emptyScenery = (): Scenery => ({ objects: [], labels: [], pickups: [] });

class BadLine extends Error {}

/// Drops `//` and block comments, leaving text inside quotes and the line numbers alone.
function withoutComments(source: string): string {
  return source.replace(/("(?:\\.|[^"\\\n])*")|\/\/[^\n]*|\/\*[\s\S]*?\*\//g, (found, quoted) =>
    quoted ?? found.replace(/[^\n]/g, ''),
  );
}

function splitArguments(list: string): string[] {
  const parts = list.match(/(?:"(?:\\.|[^"\\])*"|[^,"])+|(?<=,|^)(?=,|$)/g) ?? [];
  return parts.map((p) => p.trim());
}

/// The arguments of one call, read by position.
class Arguments {
  constructor(private readonly values: string[]) {}

  require(count: number) {
    if (this.values.length < count) throw new BadLine(`faltan datos (mínimo ${count})`);
  }

  number(at: number, name: string, min: number, max: number, fallback?: number): number {
    const raw = this.values[at];
    if (raw === undefined && fallback !== undefined) return fallback;
    const value = raw ? Number(raw) : NaN;
    if (!Number.isFinite(value) || value < min || value > max) {
      throw new BadLine(`${name} no válido: ${raw ?? ''}`);
    }
    return value;
  }

  integer(at: number, name: string, min: number, max: number, fallback?: number): number {
    const value = this.number(at, name, min, max, fallback);
    if (!Number.isInteger(value)) throw new BadLine(`${name} debe ser entero`);
    return value;
  }

  position(at: number): Vector {
    const axis = (i: number) => this.number(i, 'posición', -MAX_COORDINATE, MAX_COORDINATE);
    return { x: axis(at), y: axis(at + 1), z: axis(at + 2) };
  }

  text(at: number): string {
    const match = /^"((?:\\.|[^"\\])*)"$/.exec(this.values[at] ?? '');
    if (!match) throw new BadLine('el texto va entre comillas');
    const text = match[1].replace(/\\(.)/g, (_, c) => (c === 'n' ? '\n' : c));
    if (!text || text.length > MAX_LABEL_LENGTH) {
      throw new BadLine(`el texto va de 1 a ${MAX_LABEL_LENGTH} letras`);
    }
    return text;
  }

  /// 0xRRGGBBAA, or the same number in decimal (-1 is opaque white).
  colour(at: number): number {
    return this.integer(at, 'color', -0x80000000, 0xffffffff) >>> 0;
  }

  /// An attachment argument left at "nobody".
  unattached(at: number) {
    const raw = this.values[at];
    if (raw !== undefined && !/^(INVALID_(PLAYER|VEHICLE)_ID|0xFFFF|65535)$/i.test(raw)) {
      throw new BadLine('los textos pegados a jugadores o vehículos no se admiten');
    }
  }
}

const model = (a: Arguments, at: number) => a.integer(at, 'modelo', MIN_MODEL, MAX_MODEL);
const world = (a: Arguments, at: number, fallback: number) => a.integer(at, 'mundo', -1, 0x7fffffff, fallback);
const interior = (a: Arguments, at: number) => a.integer(at, 'interior', -1, 255, -1);
const flag = (a: Arguments, at: number, fallback: number) => a.integer(at, 'sí/no', 0, 1, fallback) === 1;

type Reader = (a: Arguments, into: Scenery) => void;

const READERS: Record<string, Reader> = {
  CreateObject(a, into) {
    a.require(7);
    into.objects.push({
      model: model(a, 0),
      position: a.position(1),
      rotation: a.position(4),
      interior: -1,
      virtualWorld: -1,
      streamDistance: OBJECT_STREAM_DISTANCE,
      drawDistance: a.number(7, 'distancia de dibujado', 0, MAX_STREAM_DISTANCE, 0),
    });
  },
  // (model, x, y, z, rx, ry, rz, world, interior, player, streamDistance, drawDistance)
  CreateDynamicObject(a, into) {
    a.require(7);
    into.objects.push({
      model: model(a, 0),
      position: a.position(1),
      rotation: a.position(4),
      virtualWorld: world(a, 7, -1),
      interior: interior(a, 8),
      streamDistance: a.number(10, 'distancia', 1, MAX_STREAM_DISTANCE, OBJECT_STREAM_DISTANCE),
      drawDistance: a.number(11, 'distancia de dibujado', 0, MAX_STREAM_DISTANCE, 0),
    });
  },
  CreatePickup(a, into) {
    a.require(5);
    into.pickups.push({
      model: model(a, 0),
      type: a.integer(1, 'tipo', 0, 23),
      position: a.position(2),
      virtualWorld: world(a, 5, 0),
    });
  },
  CreateDynamicPickup(a, into) {
    a.require(5);
    into.pickups.push({
      model: model(a, 0),
      type: a.integer(1, 'tipo', 0, 23),
      position: a.position(2),
      virtualWorld: world(a, 5, -1),
    });
  },
  // (text, colour, x, y, z, drawDistance, world, testLos)
  Create3DTextLabel(a, into) {
    a.require(6);
    into.labels.push({
      text: a.text(0),
      colour: a.colour(1),
      position: a.position(2),
      drawDistance: a.number(5, 'distancia', 1, MAX_LABEL_DISTANCE),
      virtualWorld: world(a, 6, 0),
      interior: -1,
      testLos: flag(a, 7, 0),
    });
  },
  // (text, colour, x, y, z, drawDistance, toPlayer, toVehicle, testLos, world, interior)
  CreateDynamic3DTextLabel(a, into) {
    a.require(6);
    a.unattached(6);
    a.unattached(7);
    into.labels.push({
      text: a.text(0),
      colour: a.colour(1),
      position: a.position(2),
      drawDistance: a.number(5, 'distancia', 1, MAX_LABEL_DISTANCE),
      testLos: flag(a, 8, 0),
      virtualWorld: world(a, 9, -1),
      interior: interior(a, 10),
    });
  },
};

/// `new id = Name(...);`, with the variable optional.
const CALL = /^(?:(?:new\s+)?[\w:[\]]+\s*=\s*)?(\w+)\s*\((.*)\)\s*;?$/;

/// Adds what a file describes to `into`. A bad line is reported and skipped, never fatal.
export function readMap(file: string, source: string, into: Scenery, warnings: string[]): void {
  const lines = withoutComments(source.replace(/^\uFEFF/, '')).split('\n');
  lines.forEach((raw, index) => {
    const line = raw.trim();
    if (!line) return;
    try {
      const call = CALL.exec(line);
      const reader = call && Object.hasOwn(READERS, call[1]) ? READERS[call[1]] : undefined;
      if (!call || !reader) throw new BadLine('no se entiende');
      const read = emptyScenery();
      reader(new Arguments(splitArguments(call[2])), read);
      for (const kind of ['objects', 'labels', 'pickups'] as const) {
        if (into[kind].length + read[kind].length > LIMITS[kind]) {
          throw new BadLine(`se llegó al máximo (${LIMITS[kind]})`);
        }
        (into[kind] as unknown[]).push(...read[kind]);
      }
    } catch (err) {
      if (!(err instanceof BadLine)) throw err;
      warnings.push(`${file}:${index + 1}: ${err.message}`);
    }
  });
}
