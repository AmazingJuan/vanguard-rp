#pragma once

#include <string>
#include <vector>

#include "domain/door.hpp"

namespace rp::domain {

struct Item {
    std::string key;
    std::string name;
    int quantity;
    bool usable;
    long long price;  // shops only
    int model = 0;
};

struct GroundItem {
    int id;
    std::string name;
    int model;
    Spot at;
};

/// The closest thing lying within reach of where someone stands, or nullptr.
inline const GroundItem* itemAt(const std::vector<GroundItem>& items, const Spot& at, float reach = 2.0f) {
    const GroundItem* best = nullptr;
    float nearest = reach * reach;
    for (const auto& item : items) {
        const float dx = at.x - item.at.x, dy = at.y - item.at.y, dz = at.z - item.at.z;
        const float distance = dx * dx + dy * dy + dz * dz;
        if (at.interior == item.at.interior && at.virtualWorld == item.at.virtualWorld && distance <= nearest) {
            nearest = distance;
            best = &item;
        }
    }
    return best;
}

}  // namespace rp::domain
