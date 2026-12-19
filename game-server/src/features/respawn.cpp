#include "features/respawn.hpp"

#include "core/player_session.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

void Respawn::attach() {
    tasks_.core.getPlayers().getPlayerSpawnDispatcher().addEventHandler(this);
    tasks_.core.getPlayers().getPlayerDamageDispatcher().addEventHandler(this);
    if (classes_) classes_->getEventDispatcher().addEventHandler(this);
}

void Respawn::detach() {
    tasks_.core.getPlayers().getPlayerSpawnDispatcher().removeEventHandler(this);
    tasks_.core.getPlayers().getPlayerDamageDispatcher().removeEventHandler(this);
    if (classes_) classes_->getEventDispatcher().removeEventHandler(this);
}

void Respawn::onLeave(IPlayer& player, const rp::core::PlayerSession&) {
    points_.erase(player.getID());
    dead_.erase(player.getID());
}

void Respawn::remember(rp::core::SessionTicket ticket, int skin, const rp::domain::SpawnPoint& at) {
    points_[ticket.playerId] = {ticket, skin, at};
}

void Respawn::dress(IPlayer& player, int skin) {
    player.setSkin(skin);
    const auto it = points_.find(player.getID());
    if (it != points_.end()) it->second.skin = skin;
}

void Respawn::setSpawn(IPlayer& player, int skin, Vector3 position, float angle) {
    if (auto* classData = queryExtension<IPlayerClassData>(player)) {
        classData->setSpawnInfo(PlayerClass(skin, TEAM_NONE, position, angle, WeaponSlots{}));
    }
}

bool Respawn::onPlayerRequestClass(IPlayer& player, unsigned int) {
    const auto it = points_.find(player.getID());
    if (it == points_.end()) return true;  // still logging in
    const auto& [ticket, skin, at] = it->second;
    setSpawn(player, skin, {at.x, at.y, at.z}, at.angle);
    // Next tick: open.mp still has to answer this request.
    tasks_.io.dispatch([] {}, [this, ticket = ticket] {
        if (!tasks_.sessions.find(ticket)) return;
        if (IPlayer* p = tasks_.core.getPlayers().get(ticket.playerId)) p->spawn();
    });
    return true;
}

void Respawn::onPlayerSpawn(IPlayer& player) {
    if (!dead_.erase(player.getID())) return;
    tasks_.watch(player.getID()).expectMove(Time::now());
    tasks_.watch(player.getID()).grant({100.0f, 0.0f}, Time::now());
    player.setInterior(0);
    player.setVirtualWorld(0);
}

}  // namespace rp::features
