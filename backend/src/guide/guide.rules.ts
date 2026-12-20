/// Mirror of rp.guide.GuideEvent and GuideStep.
export enum GuideEvent {
  NONE = 0,
  SPOKE = 1,
  SKIP = 2,
}

export enum GuideStep {
  SPEAK = 1,
  DEPOT = 2,
  DELIVER = 3,
  DONE = 4,
}

export interface Facts {
  spoken: boolean;
  skipped: boolean;
  carrying: boolean; // a route under way
  delivered: number; // routes finished, and the deliveries of before
}

/// Money earned ends the guide, however it was reached. Someone who goes to work
/// before saying anything is not sent back.
export function stepFor({ spoken, skipped, carrying, delivered }: Facts): GuideStep {
  if (skipped || delivered > 0) return GuideStep.DONE;
  if (carrying) return GuideStep.DELIVER;
  return spoken ? GuideStep.DEPOT : GuideStep.SPEAK;
}
