#pragma once

#include <sdk.hpp>

#include <string>
#include <vector>

#include "domain/hud_text.hpp"
#include "features/dialogs.hpp"
#include "features/feature.hpp"
#include "features/gps.hpp"
#include "features/player_tasks.hpp"
#include "infrastructure/admin_gateway.hpp"

namespace rp::features {

/// Staff: "/tp" lists every place the GPS knows, "/tp muelle" goes straight there.
class Teleport final : public Feature, public PlayerTextEventHandler {
public:
    Teleport(PlayerTasks& tasks, rp::infrastructure::AdminGateway& admin, Dialogs& dialogs, Gps& gps)
        : tasks_(tasks), admin_(admin), dialogs_(dialogs), gps_(gps) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
    }

    bool onPlayerCommandText(IPlayer& player, StringView message) override {
        const std::string_view input{message.data(), message.size()};
        if (input != "/tp" && input.substr(0, 4) != "/tp ") return false;
        const auto ticket = tasks_.inWorld(player.getID());
        if (!ticket) return true;

        const std::vector<Place> places = gps_.places();
        if (input.size() > 4) {
            const std::string typed = rp::domain::clientToUtf8(input.substr(4));
            for (const auto& place : places) {
                if (rp::domain::matches(place.name, typed)) {
                    go(*ticket, place);
                    return true;
                }
            }
            PlayerTasks::fail(player, "No conozco ese sitio. Escribe /tp para ver la lista.");
            return true;
        }
        std::vector<std::string> rows;
        for (const auto& place : places) rows.push_back(place.name);
        dialogs_.list(player, "Teletransporte", rows,
                      [this, places](IPlayer&, rp::core::SessionTicket t, const DialogReply& reply) {
                          if (reply.item >= 0 && static_cast<std::size_t>(reply.item) < places.size()) {
                              go(t, places[reply.item]);
                          }
                      });
        return true;
    }

private:
    /// Moves only once the backend allows it, which also records it.
    void go(rp::core::SessionTicket ticket, const Place& place) {
        const auto* session = tasks_.sessions.find(ticket);
        tasks_.run(ticket,
            [this, who = rp::domain::Credentials{session->accountId(), session->sessionToken()},
             character = session->characterId(), name = place.name] {
                return admin_.authorize(who, character, rp::domain::StaffAction::Teleport, character, name, 0);
            },
            [this, place](IPlayer& p, rp::core::SessionTicket, std::optional<std::string> denial) {
                if (denial) {
                    PlayerTasks::fail(p, *denial + ".");
                    return;
                }
                tasks_.watch(p.getID()).expectMove(Time::now());
                p.setInterior(0);
                p.setVirtualWorld(0);
                p.setPosition(place.position);
                p.setCameraBehind();
                PlayerTasks::say(p, "Estás en: " + place.name + ".");
            });
    }

    PlayerTasks& tasks_;
    rp::infrastructure::AdminGateway& admin_;
    Dialogs& dialogs_;
    Gps& gps_;
};

}  // namespace rp::features
