#pragma once

#include <vector>

#include "features/gps.hpp"

namespace rp::features {

/// Fixed places of the game map that the GPS always knows.
inline void addLandmarks(Gps& gps) {
    gps.add([](std::vector<Place>& places) {
        places.push_back({"Hospital", {1172.0f, -1323.3f, 15.4f}});
        places.push_back({"Aeropuerto", {1642.2f, -2335.0f, 13.5f}});
        places.push_back({"Ayuntamiento", {1481.0f, -1749.0f, 13.5f}});
        places.push_back({"Comisaría", {1553.0f, -1675.0f, 16.2f}});
        places.push_back({"Playa de Santa Maria", {369.0f, -1790.0f, 5.5f}});
    });
}

}  // namespace rp::features
