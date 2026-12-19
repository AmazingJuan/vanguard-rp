#pragma once

#include <sdk.hpp>

#include <string>
#include <vector>

#include "features/feature.hpp"
#include "features/interaction.hpp"
#include "features/proximity.hpp"

namespace rp::features {

/// What people can do with each other that needs no backend.
class Social final : public Feature {
public:
    Social(PlayerTasks& tasks, Interaction& interaction) : tasks_(tasks), interaction_(interaction) {}

    void attach() override {
        interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
            for (const auto& other : neighbours(tasks_, player)) {
                options.push_back({"Saludar a " + other.name, greet(other),
                                   rp::domain::Role::Primary, rp::domain::priority::kGreet});
                options.push_back({"Enseñar tu identificación a " + other.name, identify(other)});
            }
        });
    }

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

    std::function<void(IPlayer&, rp::core::SessionTicket)> greet(const Neighbour& other) {
        return with(other, [](IPlayer& p, IPlayer& them) {
            const std::string mine = nameOf(p);
            p.applyAnimation(AnimationData(4.1f, false, false, false, false, 0, "GANGS", "hndshkaa"),
                             PlayerAnimationSyncType_Sync);
            PlayerTasks::say(p, "Saludas a " + nameOf(them) + ".");
            PlayerTasks::say(them, mine + " te saluda.");
        });
    }

    std::function<void(IPlayer&, rp::core::SessionTicket)> identify(const Neighbour& other) {
        return with(other, [](IPlayer& p, IPlayer& them) {
            PlayerTasks::say(p, "Enseñas tu identificación a " + nameOf(them) + ".");
            PlayerTasks::say(them, "Identificación: " + nameOf(p) + ".");
        });
    }

    static std::string nameOf(IPlayer& player) {
        const StringView name = player.getName();
        return std::string(name.data(), name.size());
    }

    PlayerTasks& tasks_;
    Interaction& interaction_;
};

}  // namespace rp::features
