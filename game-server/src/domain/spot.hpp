#pragma once

#include <cmath>
#include <string>

#include "domain/theme.hpp"

namespace rp::domain {

/// A virtual world of -1 means "every world" (a counter that exists inside each door to the same interior).
inline constexpr int kAnyWorld = -1;

/// How close one stands to a point on foot (counter, depot, door, ground item) for F to act there.
/// Every such point uses it; the exceptions are the pier (an area), vehicles and neighbours.
inline constexpr float kSpotRadius = 1.8f;

/// Where someone stands, as the spot checks see it.
struct Where {
    float x = 0, y = 0, z = 0;
    int interior = 0;
    int world = 0;
};

/// The part of a spot the checks need.
struct SpotShape {
    float x = 0, y = 0, z = 0;
    int interior = 0;
    int world = 0;
    float radius = kSpotRadius;  // inside this, the spot's action is what F does
};

inline bool within(const SpotShape& s, const Where& at) {
    const float radius = s.radius;
    if (s.interior != at.interior || (s.world != kAnyWorld && s.world != at.world)) return false;
    const float dx = at.x - s.x, dy = at.y - s.y, dz = at.z - s.z;
    return dx * dx + dy * dy + dz * dz <= radius * radius;
}

/// How far `at` is from the spot, in metres.
inline float distanceTo(const SpotShape& s, const Where& at) {
    const float dx = at.x - s.x, dy = at.y - s.y, dz = at.z - s.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

/// The floating text of a place: its name and one line of what it does.
inline std::string spotText(const std::string& title, const std::string& line) {
    return std::string(theme::kTagGold) + title + "\n" + std::string(theme::kTagMuted) + line;
}

}  // namespace rp::domain
