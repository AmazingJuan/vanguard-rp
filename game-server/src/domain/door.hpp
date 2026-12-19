#pragma once

#include <string>
#include <vector>

#include "domain/spot.hpp"
#include "domain/theme.hpp"

namespace rp::domain {

struct Spot {
    float x, y, z;
    float angle;
    int interior;
    int virtualWorld;
};

struct Door {
    int id;
    std::string name;
    Spot outside;
    Spot inside;
    long long price;  // 0 when not for sale
    bool owned;
    bool shop = false;
};

/// Same numbers as rp.world.DoorAction.
enum class DoorAction {
    Enter = 1,
    Lock = 2,
    Unlock = 3,
    Buy = 4,
    Sell = 5,
    GiveKey = 6,
    ChangeLocks = 7,
    SetPrice = 8,
    Delete = 9,
};

struct DoorOption {
    DoorAction action;
    long long amount;
};

inline std::string doorActionLabel(const DoorOption& option) {
    const std::string money = "$" + std::to_string(option.amount);
    switch (option.action) {
        case DoorAction::Enter: return "Entrar";
        case DoorAction::Lock: return "Cerrar con llave";
        case DoorAction::Unlock: return "Abrir la cerradura";
        case DoorAction::Buy: return "Comprar por " + money;
        case DoorAction::Sell: return "Vender por " + money;
        case DoorAction::GiveKey: return "Dar una copia de la llave";
        case DoorAction::ChangeLocks: return "Cambiar la cerradura";
        case DoorAction::SetPrice: return "Staff: poner precio";
        case DoorAction::Delete: return "Staff: borrar puerta";
    }
    return "?";
}

/// The floating text at the street side of a door.
inline std::string doorSign(const Door& door) {
    std::string sign = std::string(theme::kTagGold) + door.name;
    if (door.price > 0) sign += "\n{5CC98A}En venta: $" + std::to_string(door.price);
    if (door.shop) sign += "\n" + std::string(theme::kTagText) + "Tienda abierta";
    return sign + "\n" + std::string(theme::kTagMuted) + (door.price > 0 ? "[F] Entrar o comprar" : "[F] Entrar");
}

struct DoorHit {
    const Door* door = nullptr;
    bool inside = false;
};

/// The door whose street side or way out is within `reach` of where someone stands.
inline DoorHit doorAt(const std::vector<Door>& doors, const Spot& at, float reach = kSpotRadius) {
    const auto near = [&](const Spot& s) {
        const float dx = at.x - s.x, dy = at.y - s.y, dz = at.z - s.z;
        return at.interior == s.interior && at.virtualWorld == s.virtualWorld &&
               dx * dx + dy * dy + dz * dz <= reach * reach;
    };
    for (const auto& door : doors) {
        if (near(door.outside)) return {&door, false};
        if (near(door.inside)) return {&door, true};
    }
    return {};
}

}  // namespace rp::domain
