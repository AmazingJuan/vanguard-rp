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
    float zoom = 1.0f;  // of the preview: above 1 shows more of it (buildings)
    int colour = 1;     // of the preview, when it is a vehicle
    bool held = false;  // in the hand
    std::string detail;  // instead of how many: the bullets of a weapon
};

/// Everything someone carries.
struct Bag {
    std::vector<Item> items;
    int slotsUsed = 0;
    int slots = 0;
    int handModel = 0;  // 0 with nothing in the hand
};

/// What a click on a card of the bag does.
enum class BagMode { Use, Give, Drop };

/// The corner of a card: how many, and whether it is the one in the hand.
inline std::string bagCaption(const Item& item) {
    const std::string many = !item.detail.empty() ? item.detail : item.quantity > 1 ? "x" + std::to_string(item.quantity) : "";
    if (!item.held) return many;
    return many.empty() ? "EN MANO" : "EN MANO " + many;
}

inline const char* bagHint(BagMode mode) {
    switch (mode) {
        case BagMode::Give: return "Clic: dar una unidad";
        case BagMode::Drop: return "Clic: soltar una unidad";
        default: return "Clic: usar o a la mano";
    }
}

struct GroundItem {
    int id;
    std::string key;
    std::string name;
    int model;
    Spot at;
    int count = 0;     // of a crate: how many things inside
    int capacity = 0;  // 0 when it is not a crate
};

/// The closest thing lying within reach of where someone stands, or nullptr.
inline const GroundItem* itemAt(const std::vector<GroundItem>& items, const Spot& at, float reach = 1.5f) {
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
