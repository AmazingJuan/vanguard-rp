#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <unordered_set>
#include <utility>
#include <vector>

#include "domain/crate.hpp"
#include "domain/item.hpp"
#include "domain/scenery.hpp"
#include "domain/weapon.hpp"

/// How things lie on the ground: crates and weapons are objects that stay still, the rest turns like a pickup.
namespace rp::domain {

/// A position is the waist of whoever stands there. Things are kept this far under it, and the floor is below.
inline constexpr float kDropBelowWaist = 0.6f;
inline constexpr float kFloorBelowDrop = 0.4f;

/// From the floor to the middle of each model. Measured by eye.
inline constexpr float kWeaponCrateHalf = 0.335f;
inline constexpr float kAmmoCrateHalf = 0.1f;
inline constexpr float kWeaponHalf = 0.05f;

/// How far from the middle of whoever leaves it a solid thing goes, so that nobody ends up inside.
inline constexpr float kStep = 0.9f;

inline bool liesStill(const GroundItem& item) { return item.capacity > 0 || isWeapon(item.key); }

struct Resting {
    Point at;
    Point rotation;
};

inline Resting restingOf(const GroundItem& item) {
    const bool weapon = isWeapon(item.key);
    const float half = weapon ? kWeaponHalf : item.model == kAmmoCrateModel ? kAmmoCrateHalf : kWeaponCrateHalf;
    return {{item.at.x, item.at.y, item.at.z - kFloorBelowDrop + half}, {weapon ? 90.0f : 0.0f, 0.0f, item.at.angle}};
}

/// Where a thing left by someone standing at `at` goes.
inline Spot atFeet(Spot at) {
    at.z -= kDropBelowWaist;
    return at;
}

/// The same, a step in front of them.
inline Spot inFront(Spot at) {
    const float turn = at.angle * 3.14159265f / 180.0f;
    at.x -= std::sin(turn) * kStep;
    at.y += std::cos(turn) * kStep;
    return atFeet(at);
}

/// The same, a step away from something they are walking to.
inline Spot awayFrom(Spot at, float x, float y) {
    const float dx = at.x - x, dy = at.y - y, length = std::sqrt(dx * dx + dy * dy);
    if (length > 0.01f) {
        at.x += dx / length * kStep;
        at.y += dy / length * kStep;
    }
    return atFeet(at);
}

/// The ids of the still things someone should have on screen: the closest first, at most `limit`. Those in `shown`
/// stay a bit beyond the range, so that they do not flicker at the edge.
inline std::vector<int> lyingAround(const std::vector<GroundItem>& items, const Viewer& who,
                                    const std::unordered_set<int>& shown, float range, std::size_t limit) {
    std::vector<std::pair<float, int>> found;
    for (const auto& item : items) {
        if (!liesStill(item) || item.at.interior != who.interior || item.at.virtualWorld != who.virtualWorld) continue;
        const float dx = item.at.x - who.at.x, dy = item.at.y - who.at.y, dz = item.at.z - who.at.z;
        const float distance = dx * dx + dy * dy + dz * dz;
        const float reach = shown.count(item.id) ? range * 1.1f : range;
        if (distance <= reach * reach) found.emplace_back(distance, item.id);
    }
    std::sort(found.begin(), found.end());
    if (found.size() > limit) found.resize(limit);
    std::vector<int> ids;
    for (const auto& [distance, id] : found) ids.push_back(id);
    return ids;
}

}  // namespace rp::domain
