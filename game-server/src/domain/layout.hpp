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

inline constexpr Rect kBoard{16.0f, 112.0f, 448.0f, 216.0f};
inline constexpr Rect kTalk{96.0f, 112.0f, 364.0f, 206.0f};  // the conversation with a neighbour, also alone on screen  // with a window open, nothing else of ours is on screen

// The depot's window with the orders, alone on screen like the board.
inline constexpr Rect kDepot{140.0f, 112.0f, 316.0f, 170.0f};

/// The card of order `slot` (from 0) inside the depot's window.
inline Rect offerCard(std::size_t slot) {
    return {kDepot.x + 6.0f, kDepot.y + 34.0f + static_cast<float>(slot) * (kCardHeight + kCardGap), kDepot.w - 12.0f,
            kCardHeight};
}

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
    static constexpr int kOffers = 5 + 2 + 3 * 5;  // window (5), heading and clock, three cards of five
    static constexpr int kFeedCards = 3 * 5;  // background, accent, title, two lines of text
    static constexpr int kXp = 3;
    static constexpr int kDelta = 1;
    static constexpr int kZoneColumn = 4 + 3 + 1;  // box, line, brand, name, up to three lines, clock
    static constexpr int kSkillBar = 6;      // frame, zone, marker, progress (2), label
    static constexpr int kHints = 4;  // box, key, label, "mantén: más"
    static constexpr int kNotices = 3;
    static constexpr int kLimit = 256;
    static constexpr int kCeiling = 128;  // what we allow ourselves

    static constexpr int total() {
        return kBoardWindow + kBoardHeader + kBoardCards + kBoardProposals + kBoardGoal + kFeedCards + kXp + kDelta +
               kZoneColumn + kSkillBar + kHints + kNotices;
    }
};

}  // namespace screen

}  // namespace rp::domain
