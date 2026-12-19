#pragma once

#include <cstdlib>
#include <string_view>

namespace rp::domain::places {

struct Point {
    float x, y, z;
};

/// Development only (AIRPORT_TEST=true, the same variable the backend reads): every place of the
/// city stands in front of the airport. See backend/src/common/test-airport.ts.
inline bool airportTest() {
    static const bool on = [] {
        const char* value = std::getenv("AIRPORT_TEST");
        return value && std::string_view(value) == "true";
    }();
    return on;
}

// They must match the backend, which is what really checks them (backend/test/airport.test.js compares them).
inline constexpr Point kCityWarehouse{2786.0f, -2417.5f, 13.6f};
inline constexpr Point kTestWarehouse{1606.0f, -2328.0f, 13.55f};
inline constexpr Point kCityPier{370.0f, -2070.0f, 7.8f};
inline constexpr Point kTestPier{1592.0f, -2329.0f, 13.55f};
inline constexpr float kCityPierRadius = 60.0f;
inline constexpr float kTestPierRadius = 6.0f;

inline Point warehouse() { return airportTest() ? kTestWarehouse : kCityWarehouse; }
inline Point pier() { return airportTest() ? kTestPier : kCityPier; }
inline float pierRadius() { return airportTest() ? kTestPierRadius : kCityPierRadius; }

}  // namespace rp::domain::places
