/// What an action set in motion besides its own pay (rp.common.Progress): news for
/// the feed on the player's screen and the experience bar.

/// Mirror of rp.common.NoteKind.
export enum NoteKind {
  INFO = 0,
  MONEY = 1,
  ERRAND = 2,
  LEVEL = 3,
  PROBLEM = 4,
}

export interface Note {
  kind: NoteKind;
  /// Short: it is the heading of a card.
  title: string;
  text: string;
  /// Money that came in (positive) or went out, to show next to the counter.
  money?: number;
  /// A place to mark on the radar, if there is none in use.
  markName?: string;
  mark?: { x: number; y: number; z: number };
}

export interface XpBar {
  gained: number;
  /// The level they are in after it.
  level: number;
  /// How full the bar was and is, 0 to 100. On a level up it fills to 100 first.
  fromPercent: number;
  toPercent: number;
  leveledUp: boolean;
}

export interface Progress {
  notes: Note[];
  xp?: XpBar;
}

export const nothing = (): Progress => ({ notes: [] });
