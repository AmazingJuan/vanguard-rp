/// What the board suggests, with no database or game.
import type { FactKind } from '../facts/facts';
import { FISHING_SPOT, Point, distance } from '../jobs/job.rules';
import { HOME, WorkKind } from '../work/work.rules';

export interface Proposal {
  text: string;
  place: string;
  position: Point;
  /// Why now, short; empty when there is nothing to add.
  reason: string;
  /// From where the person stands, in metres; 0 when it is not known.
  metres: number;
  /// About what one go pays (a route, a catch).
  pay: number;
}

export const MAX_PROPOSALS = 5;

/// What is going on in the city that can be acted on right now.
export interface Situation {
  /// What each job would pay this person.
  pay: Record<WorkKind, number>;
  raining?: boolean;
  /// Where the person is, for the distance.
  at?: Point;
  /// Kinds of fact of the missions still to do today.
  open: ReadonlySet<FactKind>;
}

interface Candidate extends Omit<Proposal, 'reason' | 'metres'> {
  reason?: string;
  kind: FactKind;
}

/// What a pending mission asks for goes first; otherwise, in this order.
export function proposalsFor({ pay, open, raining, at }: Situation): Proposal[] {
  const route = (kind: WorkKind, text: string): Candidate => ({ kind, text, place: HOME.name, position: HOME, pay: pay[kind] });
  const candidates: Candidate[] = [
    route('garbage', 'Haz una ruta de basura'),
    { kind: 'fish', text: 'Pesca en el muelle', place: 'Muelle de pesca', position: FISHING_SPOT, pay: 8, reason: raining ? 'con lluvia pican más' : undefined },
    route('bus', 'Conduce un autobús'),
    route('truck', 'Haz un viaje de camión'),
  ];
  const wanted = (c: Candidate) => (open.has(c.kind) ? 0 : 1);
  return candidates
    .map((c, i) => ({ c, i }))
    .sort((a, b) => wanted(a.c) - wanted(b.c) || a.i - b.i)
    .slice(0, MAX_PROPOSALS)
    .map(({ c }) => ({
      text: c.text,
      place: c.place,
      position: { x: c.position.x, y: c.position.y, z: c.position.z },
      reason: open.has(c.kind) ? 'de un encargo' : (c.reason ?? ''),
      metres: at ? Math.round(distance(at, c.position)) : 0,
      pay: c.pay,
    }));
}
