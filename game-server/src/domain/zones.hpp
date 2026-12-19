#pragma once

#include <string_view>

namespace rp::domain {

struct Zone {
    std::string_view name;
    float minX, minY, maxX, maxY;
};

/// Rough rectangles over the map, most specific first.
inline constexpr Zone kZones[] = {
    {"Aeropuerto de Los Santos", 1249.6f, -2668.0f, 2201.8f, -2180.0f},
    {"Muelle de Santa Maria", 72.0f, -2173.0f, 930.0f, -1680.0f},
    {"Pershing Square", 1440.0f, -1722.0f, 1583.0f, -1577.0f},
    {"Commerce", 1323.0f, -1842.0f, 1701.0f, -1577.0f},
    {"Market", 787.0f, -1416.0f, 1340.0f, -1130.0f},
    {"Centro de Los Santos", 1370.0f, -1577.0f, 1812.0f, -1030.0f},
    {"Idlewood", 1812.0f, -1852.0f, 2222.0f, -1449.0f},
    {"Ganton", 2222.0f, -1852.0f, 2632.0f, -1628.0f},
    {"East Los Santos", 2222.0f, -1628.0f, 2632.0f, -1060.0f},
    {"Jefferson", 1996.0f, -1449.0f, 2222.0f, -1126.0f},
    {"Glen Park", 1812.0f, -1350.0f, 2056.0f, -1100.0f},
    {"Willowfield", 1970.0f, -2179.0f, 2640.0f, -1852.0f},
    {"El Corona", 1692.0f, -2179.0f, 1970.0f, -1842.0f},
    {"Verona Beach", 647.0f, -1804.0f, 1183.0f, -1416.0f},
    {"Rodeo", 72.0f, -1680.0f, 647.0f, -1235.0f},
    {"Vinewood", 647.0f, -1130.0f, 1378.0f, -768.0f},
    {"Mulholland", 687.0f, -910.0f, 1700.0f, -600.0f},
    {"Los Santos", 44.6f, -2892.9f, 2997.0f, -768.0f},
    {"San Fierro", -2997.4f, -1115.5f, -1213.9f, 1659.6f},
    {"Las Venturas", 869.4f, 596.3f, 2997.0f, 2993.8f},
    {"Condado de Red", -480.0f, -768.0f, 2997.0f, 596.3f},
    {"Condado de Flint", -1213.9f, -2892.9f, 44.6f, -768.0f},
    {"Condado de Whetstone", -2997.4f, -2892.9f, -1213.9f, -1115.5f},
    {"Bone County", -480.0f, 596.3f, 869.4f, 2993.8f},
    {"Tierra Robada", -2997.4f, 1659.6f, -480.0f, 2993.8f},
};

inline std::string_view zoneName(float x, float y) {
    for (const auto& z : kZones) {
        if (x >= z.minX && x <= z.maxX && y >= z.minY && y <= z.maxY) return z.name;
    }
    return "San Andreas";
}

}  // namespace rp::domain
