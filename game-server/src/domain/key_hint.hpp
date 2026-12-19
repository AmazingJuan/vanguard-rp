#pragma once

#include <string>
#include <vector>

#include "domain/theme.hpp"

namespace rp::domain {

/// What the line near the screen's bottom says of what Y can do here: the first
/// thing, and how many more there are. Empty when there is nothing.
inline std::string keyHint(const std::vector<std::string>& labels, std::size_t room = 30) {
    if (labels.empty()) return {};
    const std::string more = labels.size() > 1 ? " +" + std::to_string(labels.size() - 1) : std::string();
    return theme::fit(labels.front(), room - more.size()) + more;
}

}  // namespace rp::domain
