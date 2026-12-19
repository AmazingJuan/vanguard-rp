/// What the board suggests, with no database or game.
import type { FactKind } from '../facts/facts';
import { DEPOT, FISHING_SPOT, Point } from '../jobs/job.rules';
import { WAREHOUSE } from '../supply/supply.rules';

export interface Proposal {
  text: string;
  place: string;
  position: Point;
  /// Why now, short; empty when there is nothing to add.
  reason: string;
}

export const MAX_PROPOSALS = 5;

/// What is going on in the city that can be acted on right now.
export interface Situation {
  /// The food shop that needs a truck the most, if any needs one.
  shop?: { name: string; position: Point; units?: number };
  raining?: boolean;
  /// The warehouse has room for more crates.
  roomForCrates: boolean;
  /// Kinds of fact of the missions still to do today.
  open: ReadonlySet<FactKind>;
}

interface Candidate extends Omit<Proposal, 'reason'> {
  reason?: string;
  kind: FactKind;
}

/// Only what exists: a shop that is full is not offered. What a pending mission
/// asks for goes first; otherwise a shop in need, then the delivery, fishing and crates.
export function proposalsFor({ shop, roomForCrates, open, raining }: Situation): Proposal[] {
  const candidates: Candidate[] = [];
  if (shop) {
    candidates.push({ kind: 'freight', text: `${shop.name} necesita comida`, place: shop.name, position: shop.position, reason: shop.units === undefined ? undefined : `quedan ${shop.units} raciones` });
  }
  candidates.push({ kind: 'delivery', text: 'Reparte un paquete', place: 'Central de reparto', position: DEPOT });
  candidates.push({ kind: 'fish', text: 'Pesca en el muelle', place: 'Muelle de pesca', position: FISHING_SPOT, reason: raining ? 'con lluvia pican más' : undefined });
  if (roomForCrates) {
    candidates.push({ kind: 'packing', text: 'Prepara cajas de comida', place: 'Almacén de alimentos', position: WAREHOUSE });
  }
  const wanted = (c: Candidate) => (open.has(c.kind) ? 0 : 1);
  return candidates
    .map((c, i) => ({ c, i }))
    .sort((a, b) => wanted(a.c) - wanted(b.c) || a.i - b.i)
    .slice(0, MAX_PROPOSALS)
    .map(({ c }) => ({
      text: c.text,
      place: c.place,
      position: c.position,
      reason: open.has(c.kind) ? 'es parte de un encargo' : (c.reason ?? ''),
    }));
}
