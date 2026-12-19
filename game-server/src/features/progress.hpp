#pragma once

#include <sdk.hpp>

#include "common/types.pb.h"
#include "features/player_tasks.hpp"

namespace rp::features {

/// Says what an action set in motion besides its own pay: levels, missions done.
inline void announce(IPlayer& player, const rp::common::Progress& progress) {
    for (const auto& note : progress.notes()) {
        PlayerTasks::say(player, note.title() + ": " + note.text(), rp::domain::theme::kGold);
    }
}

/// The money the game shows is only a reflection of the backend's balance.
inline void showCash(IPlayer& player, long long cash) {
    player.resetMoney();
    player.giveMoney(static_cast<int>(cash));
}

}  // namespace rp::features
