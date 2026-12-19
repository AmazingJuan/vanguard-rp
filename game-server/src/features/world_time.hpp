#pragma once

#include <sdk.hpp>

#include <chrono>
#include <cstdint>
#include <unordered_map>

#include "domain/theme.hpp"
#include "domain/world_clock.hpp"
#include "features/feature.hpp"

namespace rp::core {
class PlayerSession;
}

namespace rp::features {

class PlayerTasks;

std::int64_t unixNow();

/// Puts everyone on the city's hour and weather, which come from the real clock.
/// Indoors the hour is fixed and the sky clear. The game's own clock runs faster
/// than ours, so the hour is sent again only when the minute of the game changes
/// (every five seconds) or when someone comes out of an interior.
class WorldTime final : public Feature {
public:
    explicit WorldTime(PlayerTasks& tasks) : tasks_(tasks) {}

    void onTick(TimePoint now) override;

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { applied_.erase(player.getID()); }

private:
    static constexpr int kIndoorHour = 12;

    struct Applied {
        bool indoors = false;
        int weather = -1;
        int minute = -1;  // of the game day, as last sent
    };

    PlayerTasks& tasks_;
    std::unordered_map<int, Applied> applied_;
    std::int64_t warned_ = -1;  // the half hour whose change was announced
    TimePoint last_{};
};

}  // namespace rp::features
