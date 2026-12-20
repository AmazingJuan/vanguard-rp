#pragma once

#include <sdk.hpp>

#include <Server/Components/Vehicles/vehicles.hpp>

#include <atomic>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>

#include "core/session_registry.hpp"
#include "domain/crate.hpp"
#include "domain/door.hpp"
#include "features/feature.hpp"

namespace rp::infrastructure {
class InventoryGateway;
}

namespace rp::features {

class Doors;
class Hand;
class Hud;
class Interaction;
class Panels;
class PlayerTasks;
class RoleplayChat;
class Weapons;

/// Crates of weapons and magazines: the window of one on the ground, and walking with one in both arms.
/// With it there is no shooting or driving, and it ends on the ground: with F, getting into a vehicle,
/// dying or leaving the game. Whether someone carries one is what the backend says is in their hand.
class Crates final : public Feature,
                     public PlayerUpdateEventHandler,
                     public PlayerDamageEventHandler,
                     public PlayerChangeEventHandler,
                     public VehicleEventHandler {
public:
    /// What lies on the ground is the inventory's: whether one is within reach, taking it, and looking again.
    struct Ground {
        std::function<bool(IPlayer&, int)> reaches;
        std::function<void(IPlayer&, rp::core::SessionTicket, int)> pickUp;
        std::function<void()> refresh;
    };

    Crates(PlayerTasks& tasks, rp::infrastructure::InventoryGateway& inventory, IVehiclesComponent*& vehicles, Hand& hand,
           Weapons& weapons, Interaction& interaction, Panels& panels, Hud& hud, RoleplayChat& chat, Doors& doors)
        : tasks_(tasks), inventory_(inventory), vehicles_(vehicles), hand_(hand), weapons_(weapons),
          interaction_(interaction), panels_(panels), hud_(hud), chat_(chat), doors_(doors) {}

    void attach() override;
    void detach() override;
    void onTick(TimePoint now) override;
    void onJoin(IPlayer& player) override { forget(player.getID()); }
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { forget(player.getID()); }
    bool onPlayerUpdate(IPlayer& player, TimePoint now) override;
    void onPlayerDeath(IPlayer& player, IPlayer* killer, int reason) override;
    void onPlayerStateChange(IPlayer& player, PlayerState state, PlayerState) override;
    void onPlayerKeyStateChange(IPlayer& player, uint32_t newKeys, uint32_t oldKeys) override;
    void onPlayerEnterVehicle(IPlayer& player, IVehicle& vehicle, bool passenger) override;

    void ground(Ground ground) { ground_ = std::move(ground); }
    bool carrying(IPlayer& player) const { return loads_.count(player.getID()) > 0; }

    /// Crates are solid: one here would be in the way of a door.
    bool blocksDoor(const rp::domain::Spot& at) const;

    /// Opens the window of a crate on the ground.
    void open(IPlayer& player, rp::core::SessionTicket ticket, int groundId);

    /// Leaves it where they are, for someone going away: run it off the main thread, while the session is valid.
    std::function<void()> leaver(IPlayer& player, const rp::core::PlayerSession& session);

private:
    /// Someone with a crate in their arms.
    struct Load {
        rp::domain::Spot last;       // where they were last seen on foot
        TimePoint droppingUntil{};   // already being put down
        TimePoint nextPose{};
        TimePoint nextStill{};
    };

    void forget(int id) {
        loads_.erase(id);
        boarding_.erase(id);
    }
    void changed(IPlayer& player, int model);
    /// Cuts short a punch: the fists are the one weapon that cannot be taken away.
    static void holdStill(IPlayer& player);
    /// Arms down. The client keeps them up by itself after the action ends.
    static void lowerArms(IPlayer& player);
    void putDown(IPlayer& player, const rp::domain::Spot& at, bool told);
    void show(IPlayer& player, int groundId, const rp::domain::Crate& crate);
    void move(IPlayer& player, rp::core::SessionTicket ticket, int groundId, bool into, int quantity, bool weapons);
    bool near(IPlayer& player, int groundId);

    PlayerTasks& tasks_;
    rp::infrastructure::InventoryGateway& inventory_;
    IVehiclesComponent*& vehicles_;
    Hand& hand_;
    Weapons& weapons_;
    Interaction& interaction_;
    Panels& panels_;
    Hud& hud_;
    RoleplayChat& chat_;
    Doors& doors_;
    Ground ground_;
    std::unordered_map<int, Load> loads_;
    std::unordered_map<int, TimePoint> boarding_;  // getting into a vehicle with the arms still up, until
    std::atomic<bool> left_{false};  // someone left one behind: the ground must be looked at again
};

}  // namespace rp::features
