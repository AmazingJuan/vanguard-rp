#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace rp::domain {

/// What an option of the Y key is for.
/// Primary: can be what a tap does. Secondary: of this place, but only in the list.
/// General: offered everywhere, only in the list.
enum class Role { Primary, Secondary, General };

/// Among primary options, lower wins. Jobs, the dealer and the like are not here: they start
/// by stepping onto their marker (features/spots.hpp), not by a key.
namespace priority {
inline constexpr int kOngoing = 0;  // an activity already under way (pull the line in)
inline constexpr int kGround = 1;   // an item on the ground right beside you
inline constexpr int kTalk = 2;     // a person of the town to talk to
inline constexpr int kJob = 3;      // casting at the pier, the next crate at the warehouse
inline constexpr int kShop = 4;     // a shop with no known counter: its door-less fallback
inline constexpr int kVehicle = 5;  // your own vehicle
inline constexpr int kDoor = 6;     // going through the door
}  // namespace priority

/// What ranking needs to know of an option.
struct Candidate {
    Role role = Role::Secondary;
    int priority = 0;
    float distance = -1.0f;  // negative: unknown
};

/// The option a tap runs: the best priority, then the nearest when both distances
/// are known, then the first in provider order. Empty when none is primary.
inline std::optional<std::size_t> primaryOf(const std::vector<Candidate>& candidates) {
    std::optional<std::size_t> best;
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        const Candidate& c = candidates[i];
        if (c.role != Role::Primary) continue;
        if (!best) {
            best = i;
            continue;
        }
        const Candidate& b = candidates[*best];
        if (c.priority < b.priority ||
            (c.priority == b.priority && c.distance >= 0.0f && b.distance >= 0.0f && c.distance < b.distance)) {
            best = i;
        }
    }
    return best;
}

/// The order of the list: what a tap runs, the rest of this place in provider order, then the general ones.
inline std::vector<std::size_t> listOrder(const std::vector<Candidate>& candidates) {
    std::vector<std::size_t> order;
    const auto primary = primaryOf(candidates);
    if (primary) order.push_back(*primary);
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        if (candidates[i].role != Role::General && i != primary) order.push_back(i);
    }
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        if (candidates[i].role == Role::General) order.push_back(i);
    }
    return order;
}

/// Whether anything of this place besides the tap's action is in the list.
inline bool hasMoreHere(const std::vector<Candidate>& candidates) {
    const auto primary = primaryOf(candidates);
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        if (candidates[i].role != Role::General && i != primary) return true;
    }
    return false;
}

inline constexpr std::int64_t kHoldMs = 400;      // held this long, Y opens the list
inline constexpr std::int64_t kTapGuardMs = 300;  // after a tap acts, another one does nothing

enum class PressStep { Wait, OpenList, RunPrimary, Ignore };

/// What to do with a press of Y, from how long it has been held, and whether it is
/// released and whether the list is already open because of it.
inline PressStep pressStep(std::int64_t heldMs, bool released, bool listShown) {
    if (!released) return (!listShown && heldMs >= kHoldMs) ? PressStep::OpenList : PressStep::Wait;
    if (listShown) return PressStep::Ignore;
    return heldMs < kHoldMs ? PressStep::RunPrimary : PressStep::OpenList;
}

/// A tap this soon after the last one that acted is a bounce or a double tap.
inline bool tapIsRepeat(std::int64_t sinceLastTapMs) { return sinceLastTapMs >= 0 && sinceLastTapMs < kTapGuardMs; }

}  // namespace rp::domain
