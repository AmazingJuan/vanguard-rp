#pragma once

#include <algorithm>
#include <cstddef>

namespace rp::domain {

/// Screen units: the game draws on a 640 x 448 canvas.
struct Rect {
    float x, y, w, h;
};

/// The cell of a grid filled left to right, top to bottom.
inline Rect gridCell(Rect first, std::size_t index, std::size_t columns, float gap) {
    const auto column = static_cast<float>(index % columns);
    const auto row = static_cast<float>(index / columns);
    return {first.x + column * (first.w + gap), first.y + row * (first.h + gap), first.w, first.h};
}

/// Which items a page shows: [from, to).
struct Page {
    std::size_t number, count, from, to;
};

inline Page pageOf(std::size_t items, std::size_t perPage, std::size_t wanted) {
    const std::size_t count = items == 0 ? 1 : (items + perPage - 1) / perPage;
    const std::size_t number = std::min(wanted, count - 1);
    return {number, count, number * perPage, std::min(items, (number + 1) * perPage)};
}

/// Where everything on the player's screen goes, so that nothing is painted over
/// something else that can be there at the same time. Measured by eye on the
/// game's own 640 x 448 canvas, with margin: it was not checked on a client.
namespace screen {

// What the game draws by itself (never to be covered).
inline constexpr Rect kChat{0.0f, 0.0f, 420.0f, 110.0f};
inline constexpr Rect kNativeHud{536.0f, 0.0f, 104.0f, 106.0f};  // clock, weapon, bars and money counter
inline constexpr Rect kRadar{10.0f, 330.0f, 110.0f, 104.0f};

// Ours, top right: what changed, under the game's counters.
inline constexpr Rect kMoneyDelta{430.0f, 72.0f, 104.0f, 16.0f};  // left of the money counter
inline constexpr Rect kXpBar{470.0f, 108.0f, 160.0f, 14.0f};
inline constexpr float kCardHeight = 38.0f;
inline constexpr float kCardGap = 4.0f;
inline constexpr std::size_t kMaxCards = 3;
inline constexpr Rect kFeed{470.0f, 128.0f, 150.0f, 3 * kCardHeight + 2 * kCardGap};

// Ours, right edge under the feed: the bar of a skill test (marker and zone) and its progress.
inline constexpr Rect kSkill{560.0f, 262.0f, 64.0f, 170.0f};

inline constexpr Rect kTalk{96.0f, 112.0f, 364.0f, 206.0f};  // the conversation with a neighbour, also alone on screen  // with a window open, nothing else of ours is on screen

// The job centre's window, alone on screen like the board: the jobs, and under them who could come along.
inline constexpr Rect kWork{140.0f, 112.0f, 316.0f, 196.0f};
inline constexpr std::size_t kWorkJobs = 3, kWorkGuests = 3;
inline constexpr float kWorkCrewTop = 152.0f;  // from the top of the window

/// The card of job `slot` (from 0) inside the centre's window.
inline Rect workCard(std::size_t slot) {
    return {kWork.x + 6.0f, kWork.y + 24.0f + static_cast<float>(slot) * (kCardHeight + kCardGap), kWork.w - 12.0f,
            kCardHeight};
}

/// The button of person `slot` (from 0), in the row under the jobs.
inline Rect workGuest(std::size_t slot) {
    return {kWork.x + 6.0f + static_cast<float>(slot) * 102.0f, kWork.y + kWorkCrewTop + 16.0f, 100.0f, 20.0f};
}

// A crate's window, alone on screen: what is inside, the buttons to take out and put in, each pair with the
// reason it is off under it, and the one to carry it away.
inline constexpr Rect kCrate{210.0f, 130.0f, 220.0f, 188.0f};
inline constexpr Rect kCratePortrait{kCrate.x + 8.0f, kCrate.y + 26.0f, 64.0f, 64.0f};
inline constexpr float kCrateTextX = kCratePortrait.x + kCratePortrait.w + 10.0f;
inline constexpr std::size_t kCrateReasonChars = 48;  // of a reason, at 0.85
/// Button `column` of row `row` (0 takes out, 1 puts in).
inline Rect crateButton(std::size_t row, std::size_t column) {
    return gridCell({kCrate.x + 8.0f, kCrate.y + 96.0f + static_cast<float>(row) * 32.0f, 100.0f, 18.0f}, column, 2, 4.0f);
}
inline Rect crateWide(std::size_t row) { return {crateButton(row, 0).x, crateButton(row, 0).y, 204.0f, 18.0f}; }
inline Rect crateReason(std::size_t row) { return {kCrate.x + 8.0f, crateButton(row, 0).y + 19.0f, 204.0f, 11.0f}; }
inline Rect crateCarry() { return {kCrate.x + 8.0f, kCrate.y + 162.0f, 204.0f, 20.0f}; }

// The N window: one frame for every section (bag, GPS, board, vehicles, money, help). Title bar,
// a row of tabs and then the content; only the content changes. Right of the radar, under the chat.
inline constexpr Rect kPersonal{128.0f, 112.0f, 448.0f, 236.0f};
inline constexpr std::size_t kTabsMax = 6;
inline constexpr float kTabTop = 22.0f, kTabHeight = 16.0f, kTabWidth = 70.0f, kTabGap = 3.0f;
inline constexpr float kContentTop = 42.0f;  // from the top of the window
inline constexpr float kBoardShift = 17.0f;  // the board's own layout starts 25 below its origin

/// What a section may paint on: everything under the tabs, inside the frame.
inline constexpr Rect kContent{kPersonal.x + 6.0f, kPersonal.y + kContentTop, kPersonal.w - 12.0f,
                               kPersonal.h - kContentTop - 6.0f};

/// Tab `index` of the row under the title bar.
inline Rect personalTab(std::size_t index) {
    return {kPersonal.x + 6.0f + static_cast<float>(index) * (kTabWidth + kTabGap), kPersonal.y + kTabTop, kTabWidth,
            kTabHeight};
}

/// The cards of a section: two rows of four, and a column at their right for what is chosen.
inline constexpr Rect kGrid{kPersonal.x + 6.0f, kPersonal.y + 44.0f, 334.0f, 130.0f};
inline constexpr Rect kSide{kPersonal.x + 352.0f, kPersonal.y + 44.0f, 90.0f, 130.0f};

// The bag: what a click does, the pages and the slots on one row; two rows of five cards under it.
inline constexpr std::size_t kBagCards = 10;
inline Rect bagMode(std::size_t index) {
    return {kContent.x + static_cast<float>(index) * 66.0f, kContent.y + 2.0f, 64.0f, 16.0f};
}
inline constexpr Rect kBagPage{kContent.x + 200.0f, kContent.y + 2.0f, 56.0f, 16.0f};
inline constexpr Rect kBagHint{kContent.x + 262.0f, kContent.y + 2.0f, 112.0f, 16.0f};
inline constexpr Rect kBagSlots{kContent.x + 378.0f, kContent.y + 2.0f, 58.0f, 16.0f};
inline constexpr std::size_t kBagChars = 20;  // of a name, at 0.85
inline Rect bagCard(std::size_t index) {
    return gridCell({kContent.x, kContent.y + 22.0f, 84.0f, 50.0f}, index, 5, 4.0f);
}
/// The strip behind the names of a whole row of cards.
inline Rect bagNames(std::size_t row) {
    const Rect first = bagCard(row * 5);
    return {first.x, first.y + first.h - 12.0f, kContent.w, 12.0f};
}

inline constexpr std::size_t kHereMax = 6;     // options of the place, three to a row
inline constexpr std::size_t kHereChars = 28;  // what fits a button of the section
inline constexpr float kHereLabelY = 178.0f;   // from the top of the window

/// Button `index` of the "Aquí" section, at the foot of the bag.
inline Rect hereButton(std::size_t index) {
    return gridCell({kPersonal.x + 6.0f, kPersonal.y + 192.0f, 144.0f, 18.0f}, index, 3, 2.0f);
}

/// A full-width row of a list section (money, help), `index` from 0.
inline Rect listRow(std::size_t index) {
    return {kContent.x, kContent.y + 72.0f + static_cast<float>(index) * 18.0f, kContent.w, 16.0f};
}
inline constexpr std::size_t kListRows = 6;

/// The vehicle's card, inside the content: its portrait and facts on top, then two rows of four buttons, the
/// reason a button is off on a line of its own, and a third row.
inline constexpr std::size_t kVehicleButtons = 12;
inline constexpr float kVehicleGap = 4.0f;
inline constexpr float kVehicleButtonW = (kContent.w - 3.0f * kVehicleGap) / 4.0f;
inline constexpr std::size_t kVehicleChars = 21;  // what fits a button of the card
inline Rect vehiclePortrait() { return {kContent.x, kContent.y + 2.0f, 76.0f, 76.0f}; }
inline Rect vehicleFacts() { return {kContent.x + 84.0f, kContent.y + 2.0f, kContent.w - 84.0f, 76.0f}; }
inline Rect vehicleButton(std::size_t index) {
    const std::size_t row = index / 4;
    const float y = kContent.y + 82.0f + static_cast<float>(row) * 20.0f + (row == 2 ? 16.0f : 0.0f);
    return {kContent.x + static_cast<float>(index % 4) * (kVehicleButtonW + kVehicleGap), y, kVehicleButtonW, 18.0f};
}
inline Rect vehicleReason() { return {kContent.x, kContent.y + 124.0f, kContent.w, 12.0f}; }

// Ours, bottom centre, one above the other.
inline constexpr Rect kHint{220.0f, 336.0f, 200.0f, 16.0f};
inline constexpr Rect kNotice{200.0f, 356.0f, 240.0f, 22.0f};
inline constexpr Rect kZone{230.0f, 382.0f, 180.0f, 60.0f};  // up to three extra lines under the name

/// A card of the feed, `slot` counting from the top, and `shift` pixels to the right while it comes in.
inline Rect feedCard(std::size_t slot, float shift = 0.0f) {
    return {kFeed.x + shift, kFeed.y + static_cast<float>(slot) * (kCardHeight + kCardGap), kFeed.w, kCardHeight};
}

inline bool intersect(Rect a, Rect b) {
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

inline bool inside(Rect inner, Rect outer) {
    return inner.x >= outer.x && inner.y >= outer.y && inner.x + inner.w <= outer.x + outer.w &&
           inner.y + inner.h <= outer.y + outer.h;
}

/// How wide a text of `characters` characters at `size` is. The game's font is
/// proportional: this is on the wide side, so that what fits here fits there.
inline float textWidth(std::size_t characters, float size) { return static_cast<float>(characters) * size * 4.8f; }

/// The most draws each part of the screen has at the same time, in the worst case.
/// The game gives a player at most 256 text draws; this stays well below, to leave room
/// for the other windows and for anything added later.
struct DrawBudget {
    static constexpr int kBoardWindow = 5;   // frame, bar, title, close (2)
    static constexpr int kBoardHeader = 6;   // level, xp bar (2), streak, clock and weather, hint
    static constexpr int kBoardCards = 3 * 11;  // card, portrait, name, title, step (2 lines), hint, count, pay, bar (2)
    static constexpr int kBoardProposals = 1 + 3 * 4;  // heading, then box, stripe, text and distance for each
    static constexpr int kBoardGoal = 8;    // box, title, bar (2), numbers, days, button (2)
    static constexpr int kWork = 5 + 3 * 6 + 1 + 3 * 2;  // window (5), three cards of six, the line and buttons of the crew
    static constexpr int kFeedCards = 3 * 5;  // background, accent, title, two lines of text
    static constexpr int kXp = 3;
    static constexpr int kDelta = 1;
    static constexpr int kZoneColumn = 4 + 3 + 1;  // box, line, brand, name, up to three lines, clock
    static constexpr int kSkillBar = 6;      // frame, zone, marker, progress (2), label
    static constexpr int kHints = 3;  // box, key, label
    static constexpr int kNotices = 3;
    static constexpr int kFrame = 5 + 6 * 2;  // window (5) and up to six tabs of two
    static constexpr int kGridCards = 8 * 5;  // model, name bar, stripe, name, caption
    static constexpr int kBagBody = 10 * 3 + 2 + 2 + 3 * 2 + 2 + 1 + 1 + 1 + 6 * 2;  // cards (model, name, corner), two strips, the marks of the thing in the hand and the weapon out, modes, page, hint, slots, "Aquí"
    static constexpr int kGpsBody = kGridCards + 1 + 2 + 2;     // grid, mark's name, page and clear buttons
    static constexpr int kVehicleBody = 1 + 10 + 1 + 12 * 2;  // portrait, facts (two bars), reason, twelve buttons
    static constexpr int kVehiclesBody = kGridCards + 2 + 2;  // grid, two lines of help, the page button
    static constexpr int kBoardBody = kBoardHeader + kBoardCards + kBoardProposals + kBoardGoal;
    static constexpr int kMoneyBody = 4 + 1 + 6 * 3;                 // balances, heading, rows of three
    static constexpr int kHelpBody = 12;                              // lines of text
    static constexpr int kWorstBody = (kBagBody > kBoardBody ? kBagBody : kBoardBody);
    static constexpr int kPersonal = kFrame + (kWorstBody > kVehicleBody ? kWorstBody : kVehicleBody);  // the N window, worst section
    static constexpr int kLimit = 256;
    static constexpr int kCeiling = 128;  // what we allow ourselves

    static constexpr int total() {
        return kBoardWindow + 12 + kBoardHeader + kBoardCards + kBoardProposals + kBoardGoal + kFeedCards + kXp + kDelta +
               kZoneColumn + kSkillBar + kHints + kNotices;
    }
};

}  // namespace screen

}  // namespace rp::domain
