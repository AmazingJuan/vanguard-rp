#include "features/staff_commands.hpp"

#include "domain/character.hpp"
#include "domain/text_encoding.hpp"
#include "features/player_tasks.hpp"
#include "features/spectator.hpp"
#include "infrastructure/admin_gateway.hpp"

namespace rp::features {

StaffCommands::StaffCommands(PlayerTasks& tasks, rp::infrastructure::AdminGateway& admin, Spectator& spectator)
    : tasks_(tasks), admin_(admin), spectator_(spectator) {}

void StaffCommands::attach() {
    tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
}

void StaffCommands::detach() {
    tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
}

bool StaffCommands::onPlayerCommandText(IPlayer& player, StringView message) {
    const auto command = rp::domain::parseAdminCommand({message.data(), message.size()});
    if (!command) return false;

    const auto actor = tasks_.inWorld(player.getID());
    if (!actor) return true;
    if (command->action == rp::domain::StaffAction::StopSpectating) {
        spectator_.stop(player);
        return true;
    }
    const bool onSelf = command->action == rp::domain::StaffAction::Suicide;
    const auto target = onSelf ? actor
        : command->targetId < 0 ? std::nullopt : tasks_.inWorld(command->targetId);
    if (!target) {
        PlayerTasks::say(player, "Uso: /kick id motivo, /ban id horas motivo, /ir id, /traer id, /espectar id");
        return true;
    }
    perform(*actor, command->action, *target, rp::domain::clientToUtf8(command->reason), command->hours);
    return true;
}

void StaffCommands::perform(rp::core::SessionTicket actor, rp::domain::StaffAction action, rp::core::SessionTicket target,
                            const std::string& reason, int hours) {
    const auto* session = tasks_.sessions.find(actor);
    if (!session || !tasks_.sessions.find(target)) return;
    tasks_.run(
        actor,
        [this, who = rp::domain::Credentials{session->accountId(), session->sessionToken()},
         character = session->characterId(), action, victim = tasks_.sessions.find(target)->characterId(),
         reason, hours] { return admin_.authorize(who, character, action, victim, reason, hours); },
        [this, action, target](IPlayer& staff, rp::core::SessionTicket, std::optional<std::string> denial) {
            if (denial) PlayerTasks::fail(staff, *denial + ".");
            else apply(staff, target, action);
        });
}

void StaffCommands::moveNextTo(IPlayer& who, IPlayer& where) {
    tasks_.watch(who.getID()).expectMove(Time::now());
    const Vector3 at = where.getPosition();
    who.setInterior(where.getInterior());
    who.setVirtualWorld(where.getVirtualWorld());
    who.setPosition({at.x + 1.0f, at.y, at.z});
}

void StaffCommands::apply(IPlayer& staff, rp::core::SessionTicket target, rp::domain::StaffAction action) {
    IPlayer* other = tasks_.core.getPlayers().get(target.playerId);
    if (!other || !tasks_.sessions.find(target)) {
        PlayerTasks::fail(staff, "Esa persona ya se desconectó.");
        return;
    }
    using rp::domain::StaffAction;
    switch (action) {
        case StaffAction::Goto: moveNextTo(staff, *other); break;
        case StaffAction::Bring: moveNextTo(*other, staff); break;
        case StaffAction::Suicide: staff.setHealth(0.0f); break;
        case StaffAction::Teleport: break;  // features/teleport.hpp
        case StaffAction::Spectate:
            spectator_.start(staff, target);
            return;
        case StaffAction::StopSpectating: return;  // handled where it is typed
        case StaffAction::Kick:
        case StaffAction::Ban:
            PlayerTasks::say(*other, action == StaffAction::Ban
                                         ? "El staff suspendió tu cuenta."
                                         : "El staff te expulsó del servidor.");
            tasks_.kickSoon(target, "staff");
            break;
    }
    PlayerTasks::say(staff, "Hecho.");
}

}  // namespace rp::features
