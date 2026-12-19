#include "features/spectator.hpp"

#include "core/player_session.hpp"
#include "features/respawn.hpp"

namespace rp::features {

void Spectator::onLeave(IPlayer& player, const rp::core::PlayerSession&) {
    watching_.erase(player.getID());
    returning_.erase(player.getID());
}

void Spectator::start(IPlayer& staff, rp::core::SessionTicket target) {
    auto it = watching_.find(staff.getID());
    if (it == watching_.end()) {
        const Vector3 at = staff.getPosition();
        const Where was{at, staff.getRotation().ToEuler().z, staff.getInterior(), staff.getVirtualWorld(),
                        staff.getSkin(), staff.getHealth(), staff.getArmour()};
        it = watching_.emplace(staff.getID(), Watching{was, target, -2}).first;
        staff.setSpectating(true);
    }
    it->second.target = target;
    it->second.vehicle = -2;  // look again
    follow(staff, it->second);
    PlayerTasks::say(staff, "Observando. /espectar para volver.");
}

void Spectator::stop(IPlayer& staff) {
    const auto it = watching_.find(staff.getID());
    if (it == watching_.end()) {
        PlayerTasks::fail(staff, "No estás observando a nadie.");
        return;
    }
    const Where was = it->second.was;
    watching_.erase(it);
    returning_[staff.getID()] = was;
    tasks_.watch(staff.getID()).expectMove(Time::now());
    Respawn::setSpawn(staff, was.skin, was.at, was.angle);
    staff.setSpectating(false);
}

void Spectator::onPlayerSpawn(IPlayer& player) {
    const auto it = returning_.find(player.getID());
    if (it == returning_.end()) return;
    const Where was = it->second;
    returning_.erase(it);
    player.setInterior(was.interior);
    player.setVirtualWorld(was.world);
    player.setPosition(was.at);
    tasks_.watch(player.getID()).expectMove(Time::now());
    tasks_.watch(player.getID()).grant({was.health, was.armour}, Time::now());
    player.setHealth(was.health);
    player.setArmour(was.armour);
}

void Spectator::onTick(TimePoint now) {
    if (now - lastLook_ < std::chrono::seconds(1)) return;
    lastLook_ = now;
    for (auto it = watching_.begin(); it != watching_.end();) {
        IPlayer* staff = tasks_.core.getPlayers().get(it->first);
        auto& watching = it->second;
        ++it;  // stop() erases
        if (!staff) continue;
        if (!tasks_.sessions.find(watching.target)) {
            PlayerTasks::say(*staff, "Esa persona se desconectó.");
            stop(*staff);
            continue;
        }
        follow(*staff, watching);
    }
}

void Spectator::follow(IPlayer& staff, Watching& watching) {
    IPlayer* target = tasks_.core.getPlayers().get(watching.target.playerId);
    if (!target) return;
    auto* data = queryExtension<IPlayerVehicleData>(*target);
    IVehicle* vehicle = data ? data->getVehicle() : nullptr;
    const int current = vehicle ? vehicle->getID() : -1;
    if (current == watching.vehicle && staff.getInterior() == target->getInterior() &&
        staff.getVirtualWorld() == target->getVirtualWorld()) {
        return;
    }
    watching.vehicle = current;
    staff.setInterior(target->getInterior());
    staff.setVirtualWorld(target->getVirtualWorld());
    if (vehicle) staff.spectateVehicle(*vehicle, PlayerSpectateMode_Normal);
    else staff.spectatePlayer(*target, PlayerSpectateMode_Normal);
}

}  // namespace rp::features
