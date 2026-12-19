#pragma once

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

}  // namespace rp::domain
