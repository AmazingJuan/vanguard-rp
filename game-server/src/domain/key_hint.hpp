#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "domain/theme.hpp"

namespace rp::domain {

inline constexpr std::size_t kHintChars = 30;      // the line alone
inline constexpr std::size_t kHintCharsMore = 22;  // when "mantén: más" shares it
inline constexpr float kHintMoreOffset = 152.0f;   // where that note starts, from the left of the box
inline constexpr float kHintMoreSize = 0.7f;
inline constexpr const char* kHintMore = "mantén: más";

/// What the line near the screen's bottom says: the action a tap of Y runs. Empty when there is none.
inline std::string keyHint(const std::string& primary, bool more) {
    if (primary.empty()) return {};
    return theme::fit(primary, more ? kHintCharsMore : kHintChars);
}

/// What the line depends on, cheap to compare: where someone is, their state and whether a window is up.
struct Look {
    float x = 0, y = 0, z = 0;
    int interior = 0;
    int world = 0;
    int state = 0;
    bool dialog = false;
};

inline constexpr std::int64_t kFullLookMs = 1000;  // even standing still, ground items and vehicles move
inline constexpr float kMovedMetres = 0.15f;

/// Whether the ranking must run again: something about the person changed, or a full second went by.
inline bool needsLook(const std::optional<Look>& before, const Look& now, std::int64_t sinceFullMs) {
    if (!before || sinceFullMs >= kFullLookMs) return true;
    if (before->interior != now.interior || before->world != now.world || before->state != now.state ||
        before->dialog != now.dialog) {
        return true;
    }
    const float dx = before->x - now.x, dy = before->y - now.y, dz = before->z - now.z;
    return dx * dx + dy * dy + dz * dz > kMovedMetres * kMovedMetres;
}

}  // namespace rp::domain
