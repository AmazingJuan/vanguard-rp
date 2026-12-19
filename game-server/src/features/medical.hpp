#pragma once

#include <sdk.hpp>

#include <chrono>
#include <string>
#include <unordered_map>

#include "features/feature.hpp"

namespace rp::core {
class PlayerSession;
}

namespace rp::infrastructure {
class EconomyGateway;
}

namespace rp::features {

class PlayerTasks;

/// Dying costs money. The client also changes its own money on death, so the
/// real balance is shown again once the person is back on their feet.
class Medical final : public Feature, public PlayerDamageEventHandler, public PlayerSpawnEventHandler {
public:
    Medical(PlayerTasks& tasks, rp::infrastructure::EconomyGateway& economy) : tasks_(tasks), economy_(economy) {}

    void attach() override;
    void detach() override;

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { bills_.erase(player.getID()); }

    void onPlayerDeath(IPlayer& player, IPlayer*, int) override;
    void onPlayerSpawn(IPlayer& player) override;

private:
    struct Bill {
        long long charged;
        long long cash;
    };

    void show(IPlayer& player);

    PlayerTasks& tasks_;
    rp::infrastructure::EconomyGateway& economy_;
    std::unordered_map<int, Bill> bills_;
    const long long startedAt_ = std::chrono::duration_cast<std::chrono::milliseconds>(
                                     std::chrono::system_clock::now().time_since_epoch()).count();
    unsigned long long deaths_ = 0;
};

}  // namespace rp::features
