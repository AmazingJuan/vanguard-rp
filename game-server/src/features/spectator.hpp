#pragma once

#include <sdk.hpp>

#include <Server/Components/Vehicles/vehicles.hpp>

#include <chrono>
#include <unordered_map>

#include "core/session_registry.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"

namespace rp::core {
class PlayerSession;
}

namespace rp::features {

/// Staff watching someone without being there, and coming back where they were.
class Spectator final : public Feature, public PlayerSpawnEventHandler {
public:
    explicit Spectator(PlayerTasks& tasks) : tasks_(tasks) {}

    void attach() override { tasks_.core.getPlayers().getPlayerSpawnDispatcher().addEventHandler(this); }
    void detach() override { tasks_.core.getPlayers().getPlayerSpawnDispatcher().removeEventHandler(this); }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override;
    void start(IPlayer& staff, rp::core::SessionTicket target);
    void stop(IPlayer& staff);

    /// The spawn that ends spectating restores what spawn info cannot carry.
    void onPlayerSpawn(IPlayer& player) override;
    void onTick(TimePoint now) override;

private:
    struct Where {
        Vector3 at;
        float angle;
        unsigned interior;
        int world;
        int skin;
        float health, armour;
    };

    struct Watching {
        Where was;
        rp::core::SessionTicket target;
        int vehicle;  // the one the camera follows, -1 on foot
    };

    void follow(IPlayer& staff, Watching& watching);

    PlayerTasks& tasks_;
    std::unordered_map<int, Watching> watching_;
    std::unordered_map<int, Where> returning_;
    TimePoint lastLook_{};
};

}  // namespace rp::features
