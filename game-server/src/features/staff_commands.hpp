#pragma once

#include <sdk.hpp>

#include <string>

#include "domain/admin_command.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"
#include "infrastructure/admin_gateway.hpp"

namespace rp::features {

/// Carries out staff commands once the backend has authorized them.
class StaffCommands final : public Feature, public PlayerTextEventHandler {
public:
    StaffCommands(PlayerTasks& tasks, rp::infrastructure::AdminGateway& admin)
        : tasks_(tasks), admin_(admin) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
    }

    bool onPlayerCommandText(IPlayer& player, StringView message) override {
        const auto command = rp::domain::parseAdminCommand({message.data(), message.size()});
        if (!command) return false;

        const auto actor = inWorld(player.getID());
        if (!actor) return true;
        const bool onSelf = command->action == rp::domain::StaffAction::Suicide;
        const auto target = onSelf ? actor
            : command->targetId < 0 ? std::nullopt : inWorld(command->targetId);
        if (!target) {
            PlayerTasks::say(player, "Uso: /kick id motivo, /ban id horas motivo, /ir id, /traer id");
            return true;
        }

        const auto* session = tasks_.sessions.find(*actor);
        tasks_.run(
            *actor,
            [this, who = rp::domain::Credentials{session->accountId(), session->sessionToken()},
             character = session->characterId(), action = command->action,
             victim = tasks_.sessions.find(*target)->characterId(),
             reason = rp::domain::clientToUtf8(command->reason), hours = command->hours] {
                return admin_.authorize(who, character, action, victim, reason, hours);
            },
            [this, action = command->action, other = *target](
                IPlayer& staff, rp::core::SessionTicket, std::optional<std::string> denial) {
                if (denial) PlayerTasks::say(staff, *denial + ".");
                else apply(staff, other, action);
            });
        return true;
    }

private:
    std::optional<rp::core::SessionTicket> inWorld(int playerId) {
        std::optional<rp::core::SessionTicket> found;
        tasks_.sessions.forEach([&](rp::core::SessionTicket ticket, rp::core::PlayerSession& s) {
            if (ticket.playerId == playerId && s.state() == rp::core::SessionState::InGame) {
                found = ticket;
            }
        });
        return found;
    }

    static void moveNextTo(IPlayer& who, IPlayer& where) {
        const Vector3 at = where.getPosition();
        who.setInterior(where.getInterior());
        who.setVirtualWorld(where.getVirtualWorld());
        who.setPosition({at.x + 1.0f, at.y, at.z});
    }

    void apply(IPlayer& staff, rp::core::SessionTicket target, rp::domain::StaffAction action) {
        IPlayer* other = tasks_.core.getPlayers().get(target.playerId);
        if (!other || !tasks_.sessions.find(target)) {
            PlayerTasks::say(staff, "Esa persona ya se desconectó.");
            return;
        }
        using rp::domain::StaffAction;
        switch (action) {
            case StaffAction::Goto: moveNextTo(staff, *other); break;
            case StaffAction::Bring: moveNextTo(*other, staff); break;
            case StaffAction::Suicide: staff.setHealth(0.0f); break;
            case StaffAction::Kick:
            case StaffAction::Ban:
                PlayerTasks::say(*other, action == StaffAction::Ban
                                             ? "El staff suspendió tu cuenta."
                                             : "El staff te expulsó del servidor.");
                tasks_.kickSoon(target);
                break;
        }
        PlayerTasks::say(staff, "Hecho.");
    }

    PlayerTasks& tasks_;
    rp::infrastructure::AdminGateway& admin_;
};

}  // namespace rp::features
