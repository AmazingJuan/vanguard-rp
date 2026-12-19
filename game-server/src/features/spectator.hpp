#pragma once

#include <sdk.hpp>

#include <Server/Components/Vehicles/vehicles.hpp>

#include <chrono>
#include <unordered_map>

#include "features/feature.hpp"
#include "features/player_tasks.hpp"
#include "features/respawn.hpp"

namespace rp::features {

/// Staff watching someone without being there, and coming back where they were.
class Spectator final : public Feature, public PlayerSpawnEventHandler {
public:
    explicit Spectator(PlayerTasks& tasks) : tasks_(tasks) {}

    void attach() override { tasks_.core.getPlayers().getPlayerSpawnDispatcher().addEventHandler(this); }
    void detach() override { tasks_.core.getPlayers().getPlayerSpawnDispatcher().removeEventHandler(this); }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override {
        watching_.erase(player.getID());
        returning_.erase(player.getID());
    }

    void start(IPlayer& staff, rp::core::SessionTicket target) {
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

    void stop(IPlayer& staff) {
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

    /// The spawn that ends spectating restores what spawn info cannot carry.
    void onPlayerSpawn(IPlayer& player) override {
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

    void onTick(TimePoint now) override {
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

private:
    struct Where {
        Vector3 at;
        float angle;
        unsigned interior;
        int world;
        int skin;
        float health, armour;
    };

    struct Watching {
        Where was;
        rp::core::SessionTicket target;
        int vehicle;  // the one the camera follows, -1 on foot
    };

    void follow(IPlayer& staff, Watching& watching) {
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

    PlayerTasks& tasks_;
    std::unordered_map<int, Watching> watching_;
    std::unordered_map<int, Where> returning_;
    TimePoint lastLook_{};
};

}  // namespace rp::features
