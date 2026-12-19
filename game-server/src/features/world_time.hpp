#pragma once

#include <sdk.hpp>

#include <chrono>
#include <cstdint>
#include <unordered_map>

#include "domain/theme.hpp"
#include "domain/world_clock.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

inline std::int64_t unixNow() {
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch())
        .count();
}

/// Puts everyone on the city's hour and weather, which come from the real clock.
/// Indoors the hour is fixed and the sky clear. The game's own clock runs faster
/// than ours, so the hour is sent again only when the minute of the game changes
/// (every five seconds) or when someone comes out of an interior.
class WorldTime final : public Feature {
public:
    explicit WorldTime(PlayerTasks& tasks) : tasks_(tasks) {}

    void onTick(TimePoint now) override {
        if (now - last_ < std::chrono::seconds(1)) return;
        last_ = now;
        namespace world = rp::domain;
        const std::int64_t unix = unixNow();
        const auto time = world::gameTime(unix);
        const int weather = world::weatherId(world::weatherAt(unix));
        const int minuteOfDay = time.hour * 60 + time.minute;

        world::Weather coming{};
        const std::int64_t slot = unix / world::kWeatherSeconds;
        const bool warn = world::badWeatherAhead(unix, coming) && warned_ != slot;
        if (warn) warned_ = slot;

        for (IPlayer* player : tasks_.core.getPlayers().players()) {
            if (!tasks_.inWorld(player->getID())) continue;
            const bool indoors = player->getInterior() != 0;
            Applied& applied = applied_[player->getID()];
            if (indoors) {
                if (applied.indoors) continue;
                player->setTime(Hours(kIndoorHour), Minutes(0));
                player->setWeather(rp::domain::weatherId(world::Weather::Clear));
                applied = {true, -1, -1};
                continue;
            }
            // Only when the minute of the game changes or they come out of an interior.
            if (applied.indoors || applied.minute != minuteOfDay) {
                player->setTime(Hours(time.hour), Minutes(time.minute));
            }
            if (applied.indoors || applied.weather != weather) player->setWeather(weather);
            applied = {false, weather, minuteOfDay};
            if (warn) PlayerTasks::say(*player, world::weatherWarning(coming), rp::domain::theme::kMuted);
        }
    }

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
