#pragma once

#include <sdk.hpp>

#include "common/types.pb.h"
#include "features/feed.hpp"

namespace rp::features {

/// Says what an action set in motion besides its own pay: levels, errands done.
inline void announce(IPlayer& player, const rp::common::Progress& progress) { Feed::announce(player, progress); }

/// The money the game shows is only a reflection of the backend's balance.
void showCash(IPlayer& player, long long cash);

}  // namespace rp::features
