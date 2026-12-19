#pragma once

#include <sdk.hpp>

#include <vector>

#include "features/player_tasks.hpp"

namespace rp::features {

/// How close two people must be to hand things to each other.
inline constexpr float kReach = 2.5f;

inline bool within(const Vector3& a, const Vector3& b, float reach) {
    const Vector3 d = a - b;
    return d.x * d.x + d.y * d.y + d.z * d.z <= reach * reach;
}

/// Same place in the world and close enough to touch.
inline bool nextTo(IPlayer& a, IPlayer& b, float reach = kReach) {
    return a.getInterior() == b.getInterior() && a.getVirtualWorld() == b.getVirtualWorld() &&
           within(a.getPosition(), b.getPosition(), reach);
}

struct Neighbour {
    rp::core::SessionTicket ticket;
    std::string name;
};

/// The people in the world within reach of `player`.
inline std::vector<Neighbour> neighbours(PlayerTasks& tasks, IPlayer& player) {
    std::vector<Neighbour> found;
    for (IPlayer* other : tasks.core.getPlayers().players()) {
        if (other == &player || !nextTo(player, *other)) continue;
        if (const auto ticket = tasks.inWorld(other->getID())) {
            const StringView name = other->getName();
            found.push_back({*ticket, std::string(name.data(), name.size())});
        }
    }
    return found;
}

}  // namespace rp::features
