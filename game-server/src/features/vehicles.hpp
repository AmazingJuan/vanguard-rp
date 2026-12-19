#pragma once

#include <sdk.hpp>

#include <Server/Components/Vehicles/vehicles.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "common/types.pb.h"
#include "domain/vehicle.hpp"
#include "features/feature.hpp"
#include "vehicles/vehicles.pb.h"

namespace rp::core {
class PlayerSession;
}

namespace rp::infrastructure {
class VehicleGateway;
}

namespace rp::features {

class Hud;
class PlayerTasks;

/// The owned vehicles standing in the world: who can start and open them, the
/// fuel they burn and what happens to them, all reported to the backend.
class Vehicles final : public Feature,
                       public VehicleEventHandler,
                       public PlayerChangeEventHandler,
                       public PlayerTextEventHandler {
public:
    Vehicles(PlayerTasks& tasks, rp::infrastructure::VehicleGateway& gateway, IVehiclesComponent*& component,
             Hud& hud);
    void attach() override;
    void detach() override;

    /// Every vehicle, by its id in the backend.
    struct Entry {
        rp::vehicles::Vehicle data;
        int handle = -1;  // in the world, or -1
        Vector3 last{};
        float metres = 0.0f;
        float seconds = 0.0f;
        bool dirty = false;
        bool destroyed = false;
    };

    const std::map<int, Entry>& all() const { return entries_; }
    const std::vector<rp::vehicles::Model>& catalogue() const { return catalogue_; }
    const std::vector<rp::vehicles::Place>& places() const { return places_; }

    long long towFee() const { return towFee_; }

    static Vector3 vectorOf(const rp::common::Vector3& v) { return {v.x(), v.y(), v.z()}; }

    /// The vehicle of ours within reach of someone on foot, or 0.
    int nearest(IPlayer& player, float reach = 4.0f);

    /// How far the nearest vehicle of any kind is, within `reach` and in the same world: the one the
    /// game lets someone on foot get into with F. Negative when there is none.
    float nearestAny(IPlayer& player, float reach) const;

    /// How it looks right now; false when it is not in the world.
    bool stateOf(int id, rp::vehicles::VehicleState& out);

    /// The vehicle of ours the person is driving, or 0.
    int drivenBy(IPlayer& player) const;

    /// Whether engine, lights or bonnet are on right now.
    bool isOn(int id, rp::domain::Part part);

    /// What the game knows of this person at the wheel of `id`.
    rp::domain::Wheel wheelOf(IPlayer& player, int id);

    /// Switches the engine, the lights or the bonnet. The reason it cannot be done, or empty when it was.
    std::string switchPart(IPlayer& player, int id, rp::domain::Part part);
    bool occupied(int id);

    /// Takes what the backend says about a vehicle. `place` also moves it there
    /// and repairs or damages it, for one that was just bought, towed or fixed.
    void apply(const rp::vehicles::Vehicle& data, bool place);
    void remove(int id);
    void onTick(TimePoint now) override;
    void onVehicleDeath(IVehicle& vehicle, IPlayer&) override;
    void onVehicleDamageStatusUpdate(IVehicle& vehicle, IPlayer&) override;
    void onPlayerStateChange(IPlayer& player, PlayerState state, PlayerState before) override;
    bool onPlayerCommandText(IPlayer& player, StringView message) override;
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override;

private:
    static constexpr std::chrono::seconds kReportEvery{10};
    static constexpr std::chrono::seconds kRetryEvery{40};  // longer than a call can take

    void load(TimePoint now);
    IVehicle* find(const Entry& entry);
    Entry* entryOf(IVehicle& vehicle);
    void spawn(Entry& entry);
    void despawn(Entry& entry);
    static void restore(IVehicle& v, const rp::vehicles::VehicleState& state);
    static rp::vehicles::VehicleState read(IVehicle& v);
    bool holdsKey(IPlayer& player, const rp::vehicles::Vehicle& data);
    static void setEngine(IVehicle& v, bool on);
    void leftWheel(IPlayer& player);
    void showFuel(IPlayer& player, const Entry& entry);

    /// Once a second: what moved and what has its engine running.
    void look();
    void report();

    PlayerTasks& tasks_;
    rp::infrastructure::VehicleGateway& gateway_;
    IVehiclesComponent*& component_;
    Hud& hud_;
    std::map<int, Entry> entries_;
    std::map<int, int> driving_;  // player -> vehicle
    std::map<int, int> seated_;   // player -> vehicle they are in, at the wheel or not
    std::vector<rp::vehicles::Model> catalogue_;
    std::vector<rp::vehicles::Place> places_;
    long long towFee_ = 0;
    bool loaded_ = false;
    TimePoint nextLoad_{};
    TimePoint lastLook_{};
    TimePoint lastReport_{};
};

}  // namespace rp::features
