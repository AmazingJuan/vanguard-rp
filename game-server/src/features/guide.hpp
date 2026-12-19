#pragma once

#include <sdk.hpp>

#include <string>
#include <unordered_map>

#include "domain/guide.hpp"
#include "features/delivery.hpp"
#include "features/feature.hpp"
#include "features/gps.hpp"
#include "features/hud.hpp"
#include "features/player_tasks.hpp"
#include "infrastructure/guide_gateway.hpp"

namespace rp::features {

/// Leads someone new from hello to their first pay, one line at a time.
class Guide final : public Feature, public PlayerTextEventHandler {
public:
    Guide(PlayerTasks& tasks, rp::infrastructure::GuideGateway& guide, Delivery& delivery, Gps& gps, Hud& hud)
        : tasks_(tasks), guide_(guide), delivery_(delivery), gps_(gps), hud_(hud) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { steps_.erase(player.getID()); }

    /// Someone just appeared in the world.
    void arrived(rp::core::SessionTicket ticket) { ask(ticket, rp::guide::GUIDE_EVENT_NONE, false); }

    /// They said something in character.
    void spoke(IPlayer& player) {
        const auto it = steps_.find(player.getID());
        if (it == steps_.end() || it->second != rp::domain::GuideStep::Speak) return;
        if (const auto ticket = tasks_.inWorld(player.getID())) ask(*ticket, rp::guide::GUIDE_EVENT_SPOKE, false);
    }

    /// Their delivery started, ended or was dropped.
    void worked(IPlayer& player) {
        const auto it = steps_.find(player.getID());
        if (it == steps_.end() || it->second == rp::domain::GuideStep::Done) return;
        if (const auto ticket = tasks_.inWorld(player.getID())) ask(*ticket, rp::guide::GUIDE_EVENT_NONE, false);
    }

    bool onPlayerCommandText(IPlayer& player, StringView message) override {
        const std::string_view input{message.data(), message.size()};
        if (input != "/guia" && input != "/guia saltar") return false;
        if (const auto ticket = tasks_.inWorld(player.getID())) {
            const bool skip = input != "/guia";
            ask(*ticket, skip ? rp::guide::GUIDE_EVENT_SKIP : rp::guide::GUIDE_EVENT_NONE, true);
        }
        return true;
    }

private:
    void ask(rp::core::SessionTicket ticket, rp::guide::GuideEvent event, bool repeat) {
        const auto* session = tasks_.sessions.find(ticket);
        tasks_.run(ticket,
            [this, who = rp::domain::Credentials{session->accountId(), session->sessionToken()},
             character = session->characterId(), event] { return guide_.advance(who, character, event); },
            [this, repeat](IPlayer& p, rp::core::SessionTicket, std::optional<rp::domain::GuideStep> step) {
                if (step) show(p, *step, repeat);
            });
    }

    void show(IPlayer& player, rp::domain::GuideStep step, bool repeat) {
        using rp::domain::GuideStep;
        namespace theme = rp::domain::theme;
        const auto it = steps_.find(player.getID());
        const bool first = it == steps_.end();
        const GuideStep before = first ? step : it->second;
        steps_[player.getID()] = step;

        if (step == GuideStep::Done) {
            hud_.objective(player, "");
            if (before == GuideStep::Depot) gps_.clear(player);
            if (before != GuideStep::Done) {
                hud_.notice(player, "Ya conoces lo básico");
                PlayerTasks::say(player, "Listo. Mantén Y junto a alguien para saludar. Dudas: /duda; aquí cerca: /ayuda.",
                                 theme::kGold);
            } else if (first || repeat) {
                PlayerTasks::say(player, "Y: toca para puertas, hablar y recoger; mantén para más. Los trabajos se abren al pisar su icono. N: mochila. /ayuda y /duda.",
                                 theme::kMuted);
            }
            return;
        }

        const bool carrying = delivery_.working(player.getID());
        const auto text = rp::domain::guideText(step, carrying);
        hud_.objective(player, std::string(text.objective));
        if (!first && before == step && !repeat) return;

        PlayerTasks::say(player, std::string(text.how), theme::kGold);
        if (first) PlayerTasks::say(player, "Si ya sabes jugar: /guia saltar", theme::kMuted);
        const bool toDepot = step == GuideStep::Depot || (step == GuideStep::Deliver && !carrying);
        if (toDepot) {
            gps_.guideTo(player, {"Central de reparto", Delivery::depot()}, [](IPlayer& arrived) {
                PlayerTasks::say(arrived, "Párate en el icono de la central: se abre solo la ventana de pedidos.", rp::domain::theme::kGold);
            });
        }
    }

    PlayerTasks& tasks_;
    rp::infrastructure::GuideGateway& guide_;
    Delivery& delivery_;
    Gps& gps_;
    Hud& hud_;
    std::unordered_map<int, rp::domain::GuideStep> steps_;
};

}  // namespace rp::features
