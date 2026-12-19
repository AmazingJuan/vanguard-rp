#pragma once

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "domain/theme.hpp"

namespace rp::domain {

/// A virtual world of -1 means "every world" (a counter that exists inside each door to the same interior).
inline constexpr int kAnyWorld = -1;

/// Where someone stands, as the spot checks see it.
struct Where {
    float x = 0, y = 0, z = 0;
    int interior = 0;
    int world = 0;
};

/// The part of a spot the checks need.
struct SpotShape {
    int id = 0;
    float x = 0, y = 0, z = 0;
    int interior = 0;
    int world = 0;
    float radius = 2.0f;      // stepping inside this fires it
    float exitRadius = 3.0f;  // and it re-arms only after being left beyond this
};

inline bool within(const SpotShape& s, const Where& at, float radius) {
    if (s.interior != at.interior || (s.world != kAnyWorld && s.world != at.world)) return false;
    const float dx = at.x - s.x, dy = at.y - s.y, dz = at.z - s.z;
    return dx * dx + dy * dy + dz * dz <= radius * radius;
}

/// The floating text of a place: its name and one line of what it does.
inline std::string spotText(const std::string& title, const std::string& line) {
    return std::string(theme::kTagGold) + title + "\n" + std::string(theme::kTagMuted) + line;
}

/// What one person has stepped into. A spot fires once when they walk into it, and again only
/// after they have left it. Where they appear from nowhere (login, spawn, a teleport or a door)
/// is not stepping in, and neither is being inside while something else prevented it
/// (a window open, driving): they have to go out and come back.
class SpotWatch {
public:
    /// More than this between two looks (metres) is a teleport, never a walk.
    static constexpr float kJump = 10.0f;

    /// The spot to run now, or -1. `free` is whether this person may act at this moment.
    int step(const std::vector<SpotShape>& spots, const Where& at, bool free) {
        const bool jumped = !seen_ || last_.interior != at.interior || last_.world != at.world ||
                            distanceSquared(last_, at) > kJump * kJump;
        seen_ = true;
        last_ = at;
        std::vector<int> now;
        int fire = -1;
        for (const auto& spot : spots) {
            const bool was = contains(spot.id);
            if (!within(spot, at, was ? spot.exitRadius : spot.radius)) continue;
            now.push_back(spot.id);
            if (!was && !jumped && free && fire < 0) fire = spot.id;
        }
        in_ = std::move(now);
        return fire;
    }

    /// Whether it is the same place as the last look (nothing to recompute).
    bool unchanged(const Where& at) const {
        return seen_ && last_.interior == at.interior && last_.world == at.world &&
               distanceSquared(last_, at) < 0.0001f;
    }

private:
    static float distanceSquared(const Where& a, const Where& b) {
        const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
        return dx * dx + dy * dy + dz * dz;
    }

    bool contains(int id) const {
        for (int in : in_) {
            if (in == id) return true;
        }
        return false;
    }

    bool seen_ = false;
    Where last_;
    std::vector<int> in_;
};

}  // namespace rp::domain
