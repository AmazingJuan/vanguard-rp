#include "features/world_time.hpp"

#include "core/player_session.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

std::int64_t unixNow() {
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch())
        .count();
}

void WorldTime::onTick(TimePoint now) {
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

}  // namespace rp::features
