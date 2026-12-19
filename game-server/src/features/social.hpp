#pragma once

#include <sdk.hpp>

#include <string>
#include <vector>

#include "core/session_registry.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"
#include "features/proximity.hpp"

namespace rp::features {

class Interaction;
class RoleplayChat;

/// What people can do with each other that needs no backend.
class Social final : public Feature {
public:
    Social(PlayerTasks& tasks, Interaction& interaction, RoleplayChat& chat);
    void attach() override;

private:
    /// Runs `act` only if the other person is still there and next to you.
    template <typename Act>
    auto with(Neighbour other, Act act) {
        return [this, other, act](IPlayer& p, rp::core::SessionTicket) {
            IPlayer* them = tasks_.core.getPlayers().get(other.ticket.playerId);
            if (!them || !tasks_.sessions.find(other.ticket) || !nextTo(p, *them)) {
                PlayerTasks::say(p, other.name + " ya no está a tu lado.");
                return;
            }
            act(p, *them);
        };
    }

    std::function<void(IPlayer&, rp::core::SessionTicket)> greet(const Neighbour& other);
    std::function<void(IPlayer&, rp::core::SessionTicket)> identify(const Neighbour& other);
    static std::string nameOf(IPlayer& player);

    PlayerTasks& tasks_;
    Interaction& interaction_;
    RoleplayChat& chat_;
};

}  // namespace rp::features
