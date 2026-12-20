#pragma once

#include <cmath>
#include <string>
#include <vector>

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

/// For each marker wanted now, which of those already up is the same one, or -1 to put it up. Each is used once.
/// What stays must not be touched: taking a marker down and up again makes it blink on every screen.
inline std::vector<int> markersKept(const std::vector<std::string>& up, const std::vector<std::string>& wanted) {
    std::vector<bool> used(up.size(), false);
    std::vector<int> out;
    for (const auto& key : wanted) {
        int found = -1;
        for (std::size_t i = 0; i < up.size() && found < 0; ++i) {
            if (!used[i] && up[i] == key) found = static_cast<int>(i);
        }
        if (found >= 0) used[found] = true;
        out.push_back(found);
    }
    return out;
}

/// The floating text of a place: its name and one line of what it does.
inline std::string spotText(const std::string& title, const std::string& line) {
    return std::string(theme::kTagGold) + title + "\n" + std::string(theme::kTagMuted) + line;
}

}  // namespace rp::domain
