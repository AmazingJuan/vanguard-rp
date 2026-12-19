#pragma once

#include <sdk.hpp>

#include <vector>

#include "core/session_registry.hpp"

namespace rp::features {

class PlayerTasks;

/// How close two people must be to hand things to each other.
inline constexpr float kReach = 2.5f;

bool within(const Vector3& a, const Vector3& b, float reach);

/// Same place in the world and close enough to touch.
bool nextTo(IPlayer& a, IPlayer& b, float reach = kReach);

struct Neighbour {
    rp::core::SessionTicket ticket;
    std::string name;
};

/// The people in the world within reach of `player`.
std::vector<Neighbour> neighbours(PlayerTasks& tasks, IPlayer& player);

}  // namespace rp::features
