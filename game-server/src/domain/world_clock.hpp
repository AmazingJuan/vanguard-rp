#pragma once

#include <cstdint>
#include <string>

/// The hour and weather of the city. Both come from the real clock, so they are
/// the same for everyone and after a restart, and the weather can be announced.
namespace rp::domain {

inline constexpr std::int64_t kGameDaySeconds = 2 * 60 * 60;  // a game day lasts two real hours
inline constexpr std::int64_t kSecondsPerGameMinute = kGameDaySeconds / (24 * 60);
inline constexpr std::int64_t kWeatherSeconds = 30 * 60;
/// How long before a change a coming rain or fog is announced.
inline constexpr std::int64_t kWeatherWarning = 2 * 60;

struct GameTime {
    int hour;
    int minute;
};

inline GameTime gameTime(std::int64_t unixSeconds) {
    const int minuteOfDay = static_cast<int>((unixSeconds % kGameDaySeconds) / kSecondsPerGameMinute);
    return {minuteOfDay / 60, minuteOfDay % 60};
}

inline std::string clockText(GameTime time) {
    const auto two = [](int n) { return (n < 10 ? "0" : "") + std::to_string(n); };
    return two(time.hour) + ":" + two(time.minute);
}

enum class Weather { Clear, Cloudy, Rain, Fog };

/// Worked out from the number of the half hour, not drawn: clear most of the time.
inline Weather weatherOfSlot(std::int64_t slot) {
    auto z = static_cast<std::uint64_t>(slot) + 0x9E3779B97F4A7C15ull;  // splitmix64
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    z ^= z >> 31;
    const int roll = static_cast<int>(z % 100);
    if (roll < 62) return Weather::Clear;
    if (roll < 82) return Weather::Cloudy;
    if (roll < 93) return Weather::Rain;
    return Weather::Fog;
}

inline Weather weatherAt(std::int64_t unixSeconds) { return weatherOfSlot(unixSeconds / kWeatherSeconds); }

/// The game's weather ids. Never the sandstorm (19) nor the underground (20).
inline int weatherId(Weather weather) {
    switch (weather) {
        case Weather::Clear: return 1;   // sunny, Los Santos
        case Weather::Cloudy: return 4;  // cloudy, Los Santos
        case Weather::Rain: return 8;
        case Weather::Fog: return 9;
    }
    return 1;
}

/// Seconds left of the current half hour.
inline std::int64_t untilWeatherChange(std::int64_t unixSeconds) {
    return kWeatherSeconds - unixSeconds % kWeatherSeconds;
}

/// What is about to start, when it is rain or fog and the change is near.
/// Said once per change by whoever calls this: see `weatherOfSlot` for the slot.
inline bool badWeatherAhead(std::int64_t unixSeconds, Weather& coming) {
    if (untilWeatherChange(unixSeconds) > kWeatherWarning) return false;
    coming = weatherOfSlot(unixSeconds / kWeatherSeconds + 1);
    return (coming == Weather::Rain || coming == Weather::Fog) && coming != weatherAt(unixSeconds);
}

inline const char* weatherWarning(Weather weather) {
    return weather == Weather::Rain ? "En unos minutos empezará a llover." : "En unos minutos llegará la niebla.";
}

}  // namespace rp::domain
