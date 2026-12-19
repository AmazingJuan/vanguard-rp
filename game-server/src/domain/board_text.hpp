#pragma once

#include <string>

#include "domain/theme.hpp"

namespace rp::domain {

/// One line of the board for a mission: what it asks, how far along and what it pays.
inline std::string missionLine(const std::string& name, int done, int target, long long reward, bool paid) {
    if (paid) return theme::fit(name, 28) + "  Hecho";
    return theme::fit(name, 28) + "  " + std::to_string(done) + "/" + std::to_string(target) + "  $" +
           std::to_string(reward);
}

}  // namespace rp::domain
