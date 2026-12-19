#pragma once

#include <vector>

namespace rp::features {

class Gps;

/// Fixed places of the game map that the GPS always knows.
void addLandmarks(Gps& gps);

}  // namespace rp::features
