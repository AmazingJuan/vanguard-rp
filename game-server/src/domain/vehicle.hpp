#pragma once

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "domain/theme.hpp"

namespace rp::domain {

/// Mirrors rp.vehicles.VehicleAction.
enum class VehicleAction {
    Lock = 1,
    Unlock = 2,
    Trunk = 3,
    Refuel = 4,
    Repair = 5,
    GiveKey = 6,
    ChangeLocks = 7,
    Sell = 8,
    Tow = 9,
};

/// Mirrors rp.vehicles.PlaceKind.
enum class PlaceKind { Dealer = 1, Depot = 2, Fuel = 3, Workshop = 4 };

struct VehicleOption {
    VehicleAction action;
    long long amount;
};

inline std::string vehicleActionLabel(const VehicleOption& o) {
    const std::string price = " ($" + std::to_string(o.amount) + ")";
    switch (o.action) {
        case VehicleAction::Lock: return "Cerrar con llave";
        case VehicleAction::Unlock: return "Abrir la cerradura";
        case VehicleAction::Trunk: return "Maletero";
        case VehicleAction::Refuel: return "Repostar" + price;
        case VehicleAction::Repair: return "Reparar" + price;
        case VehicleAction::GiveKey: return "Dar una copia de la llave";
        case VehicleAction::ChangeLocks: return "Cambiar la cerradura";
        case VehicleAction::Sell: return "Vender" + price;
        case VehicleAction::Tow: return "Traer con la grúa" + price;
    }
    return "?";
}

/// How far a vehicle moved between two looks at it. A jump that no vehicle can
/// make in a second (a teleport, a tow) is not driving.
inline float drivenMetres(float dx, float dy, float dz) {
    const float metres = std::sqrt(dx * dx + dy * dy + dz * dz);
    return metres <= 100.0f ? metres : 0.0f;
}

/// What the driver reads: "Gasolina 32/55 L".
inline std::string fuelText(float fuel, float tank) {
    if (fuel <= 0.0f) return "Sin gasolina";
    char text[32];
    std::snprintf(text, sizeof text, "Gasolina %d/%d L", static_cast<int>(std::ceil(fuel)), static_cast<int>(tank));
    return text;
}

}  // namespace rp::domain
