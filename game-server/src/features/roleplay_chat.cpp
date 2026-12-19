#include "features/roleplay_chat.hpp"

#include "core/player_session.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

RoleplayChat::RoleplayChat(PlayerTasks& tasks)
    : tasks_(tasks) {}

void RoleplayChat::attach() {
    tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
}

void RoleplayChat::detach() {
    tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
}

void RoleplayChat::onLeave(IPlayer& player, const rp::core::PlayerSession&) {
    limiters_.erase(player.getID());
    gates_.erase(player.getID());
}

void RoleplayChat::act(IPlayer& player, const std::string& what) {
    if (!tasks_.inWorld(player.getID())) return;
    if (!gates_[player.getID()].allow(rp::domain::ActionGate::Clock::now())) return;
    broadcast(player, rp::domain::ChatType::Me, what + " *", rp::domain::ChatSystem::kDefaultRadius);
}

bool RoleplayChat::onPlayerText(IPlayer& player, StringView message) {
    send(player, {rp::domain::ChatType::Normal, {message.data(), message.size()},
                  rp::domain::ChatSystem::kDefaultRadius});
    return false;  // never fall back to the global chat
}

bool RoleplayChat::onPlayerCommandText(IPlayer& player, StringView message) {
    const std::string_view input{message.data(), message.size()};
    const auto line = rp::domain::parseChatCommand(input);
    if (!line) return false;
    if (line->text.empty()) PlayerTasks::fail(player, "Falta el texto. Mira /ayuda.");
    else send(player, *line);
    return true;
}

rp::domain::ProximityRecipient RoleplayChat::locate(IPlayer& p) {
    const Vector3 at = p.getPosition();
    return {p.getID(), {at.x, at.y, at.z}, p.getVirtualWorld(), static_cast<int>(p.getInterior())};
}

void RoleplayChat::send(IPlayer& sender, const rp::domain::ChatLine& line) {
    if (!tasks_.inWorld(sender.getID())) return;
    if (!limiters_[sender.getID()].allow(rp::domain::FloodLimiter::Clock::now())) {
        PlayerTasks::fail(sender, "Vas muy rápido, espera un momento.");
        return;
    }

    if (spoke_ && line.type != rp::domain::ChatType::OocLocal) spoke_(sender);
    broadcast(sender, line.type, rp::domain::clientToUtf8(line.text), line.radius);
}

void RoleplayChat::broadcast(IPlayer& sender, rp::domain::ChatType type, const std::string& utf8, float radius) {
    std::vector<rp::domain::ProximityRecipient> candidates;
    for (IPlayer* other : tasks_.core.getPlayers().players()) {
        if (tasks_.inWorld(other->getID())) candidates.push_back(locate(*other));
    }
    const StringView name = sender.getName();
    const std::string message =
        rp::domain::ChatSystem::formatMessage(type, std::string(name.data(), name.size()), utf8);
    for (int id : rp::domain::ChatSystem::filterRecipientsInRange(locate(sender), candidates, radius)) {
        if (IPlayer* recipient = tasks_.core.getPlayers().get(id)) {
            PlayerTasks::say(*recipient, message, rp::domain::ChatSystem::colourOf(type));
        }
    }
}

}  // namespace rp::features
