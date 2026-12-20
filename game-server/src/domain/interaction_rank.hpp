#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace rp::domain {

/// What an option is for.
/// Primary: can be what F does here. Secondary: of this place or of what you are doing, only in the
/// "Aquí" section of the N window. General: a button of the N window, offered everywhere.
enum class Role { Primary, Secondary, General };

/// Among primary options, lower wins. The stops of a route are done by themselves on arrival: not here.
namespace priority {
inline constexpr int kOngoing = 0;  // an activity already under way (pull the line in)
inline constexpr int kGround = 1;   // an item on the ground right beside you
inline constexpr int kSpot = 2;     // the counter, job centre, depot or dealer you stand in
inline constexpr int kTalk = 3;     // a person of the town to talk to
inline constexpr int kDoor = 4;     // going through the door (or its menu, when it is for sale)
inline constexpr int kLoad = 5;     // putting down the crate in your arms: you still go through doors with it
inline constexpr int kPier = 6;     // casting at the pier
inline constexpr int kPerson = 7;   // another player beside you
}  // namespace priority

/// A vehicle this close is what F is for: the game gets you in, so we do nothing.
inline constexpr float kVehicleReach = 4.0f;

/// What ranking needs to know of an option.
struct Candidate {
    Role role = Role::Secondary;
    int priority = 0;
    float distance = -1.0f;  // negative: unknown
};

/// The primary option with the best priority, then the nearest when both distances
/// are known, then the first in provider order. Empty when none is primary.
inline std::optional<std::size_t> primaryOf(const std::vector<Candidate>& candidates) {
    std::optional<std::size_t> best;
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        const Candidate& c = candidates[i];
        if (c.role != Role::Primary) continue;
        if (!best) {
            best = i;
            continue;
        }
        const Candidate& b = candidates[*best];
        if (c.priority < b.priority ||
            (c.priority == b.priority && c.distance >= 0.0f && b.distance >= 0.0f && c.distance < b.distance)) {
            best = i;
        }
    }
    return best;
}

/// What F does (and the line says): the best primary option, unless a vehicle within reach is closer
/// than its target. `vehicleDistance` is negative when there is none. What is under way always goes on,
/// and an option whose distance is unknown is taken to be farther than any vehicle.
inline std::optional<std::size_t> actionFor(const std::vector<Candidate>& candidates, float vehicleDistance) {
    const auto best = primaryOf(candidates);
    if (!best) return best;
    const Candidate& c = candidates[*best];
    if (c.priority == priority::kOngoing || vehicleDistance < 0.0f || vehicleDistance > kVehicleReach) return best;
    if (c.distance >= 0.0f && c.distance <= vehicleDistance) return best;
    return std::nullopt;
}

inline constexpr std::int64_t kTapGuardMs = 300;  // after F acts, another press does nothing

/// A press this soon after the last one that acted is a bounce or a double press.
inline bool tapIsRepeat(std::int64_t sinceLastTapMs) { return sinceLastTapMs >= 0 && sinceLastTapMs < kTapGuardMs; }

}  // namespace rp::domain
