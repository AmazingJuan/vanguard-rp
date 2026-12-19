#pragma once

#include <sdk.hpp>

#include <string>
#include <unordered_map>

#include "core/session_registry.hpp"
#include "domain/guide.hpp"
#include "features/feature.hpp"
#include "guide/guide.pb.h"

namespace rp::core {
class PlayerSession;
}

namespace rp::infrastructure {
class GuideGateway;
}

namespace rp::features {

class Delivery;
class Gps;
class Hud;
class PlayerTasks;

/// Leads someone new from hello to their first pay, one line at a time.
class Guide final : public Feature, public PlayerTextEventHandler {
public:
    Guide(PlayerTasks& tasks, rp::infrastructure::GuideGateway& guide, Delivery& delivery, Gps& gps, Hud& hud);
    void attach() override;
    void detach() override;

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { steps_.erase(player.getID()); }

    /// Someone just appeared in the world.
    void arrived(rp::core::SessionTicket ticket) { ask(ticket, rp::guide::GUIDE_EVENT_NONE, false); }

    /// They said something in character.
    void spoke(IPlayer& player);

    /// Their delivery started, ended or was dropped.
    void worked(IPlayer& player);
    bool onPlayerCommandText(IPlayer& player, StringView message) override;
private:
    void ask(rp::core::SessionTicket ticket, rp::guide::GuideEvent event, bool repeat);
    void show(IPlayer& player, rp::domain::GuideStep step, bool repeat);

    PlayerTasks& tasks_;
    rp::infrastructure::GuideGateway& guide_;
    Delivery& delivery_;
    Gps& gps_;
    Hud& hud_;
    std::unordered_map<int, rp::domain::GuideStep> steps_;
};

}  // namespace rp::features
