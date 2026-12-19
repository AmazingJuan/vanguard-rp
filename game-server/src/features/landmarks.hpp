#pragma once

#include <vector>

#include "features/gps.hpp"

namespace rp::features {

/// Fixed places of the game map that the GPS always knows.
inline void addLandmarks(Gps& gps) {
    gps.add([](std::vector<Place>& places) {
        // Models of the game's own map (names from dev.prineside.com/en/gtasa_samp_model_id): the
        // building of each place. They are big: the preview may need a larger zoom on a client.
        places.push_back({"Hospital", {1172.0f, -1323.3f, 15.4f}, 5403, 1.0f});       // laehospital1
        places.push_back({"Aeropuerto", {1642.2f, -2335.0f, 13.5f}, 3968, 1.0f});     // AIRPORT_FRONT
        places.push_back({"Ayuntamiento", {1481.0f, -1749.0f, 13.5f}, 3980, 1.0f});   // LAcityhall1_LAn
        places.push_back({"Comisaría", {1553.0f, -1675.0f, 16.2f}, 3975, 1.0f});      // PoliceSt01_LAn
        places.push_back({"Playa de Santa Maria", {369.0f, -1790.0f, 5.5f}, 1598});   // beachball
    });
}

}  // namespace rp::features
