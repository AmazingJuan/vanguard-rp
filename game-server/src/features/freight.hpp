#pragma once

#include <sdk.hpp>

#include <Server/Components/Vehicles/vehicles.hpp>

#include <string>
#include <unordered_map>

#include "core/session_registry.hpp"
#include "domain/character.hpp"
#include "domain/places.hpp"
#include "domain/spot.hpp"
#include "features/feature.hpp"
#include "infrastructure/job_gateway.hpp"

namespace rp::core {
class PlayerSession;
}

namespace rp::infrastructure {
class SupplyGateway;
}

namespace rp::features {

class Dialogs;
class Gps;
class Hud;
class Interaction;
class PlayerTasks;
class Spots;

/// The food warehouse: step onto its marker to pack crates, or to drive a truckload to the shop that needs it.
class Freight final : public Feature, public PlayerTextEventHandler {
public:
    Freight(PlayerTasks& tasks, rp::infrastructure::SupplyGateway& supply, IVehiclesComponent*& vehicles, Spots& spots,
            Dialogs& dialogs, Interaction& interaction, Hud& hud, Gps& gps);
    void attach() override;
    void detach() override;
    bool onPlayerCommandText(IPlayer& player, StringView message) override;

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { park(player.getID()); }

private:
    /// Its two jobs, in a window; with a load already out, only the crates.
    void openWarehouse(IPlayer& player, rp::core::SessionTicket);

    inline static const Vector3 kWarehouse{rp::domain::places::warehouse().x, rp::domain::places::warehouse().y,
                                           rp::domain::places::warehouse().z};
    static constexpr int kTruck = 414;  // Mule

    static bool atWarehouse(IPlayer& player);
    static rp::infrastructure::Position positionOf(IPlayer& player);
    rp::domain::Credentials credentials(rp::core::SessionTicket ticket);
    std::string characterOf(rp::core::SessionTicket ticket);

    /// `again`: the window comes back after the crate, so packing the next one is one click.
    void pack(IPlayer& player, rp::core::SessionTicket ticket, bool again = false);
    void start(IPlayer& player, rp::core::SessionTicket ticket);

    /// Takes a new load, or asks again where the current one goes.
    void ask(rp::core::SessionTicket ticket, bool starting, rp::infrastructure::Position at);
    void finish(IPlayer& player, rp::core::SessionTicket ticket);
    void cancel(IPlayer& player, rp::core::SessionTicket ticket);

    /// The truck is only lent for the length of a trip.
    void lend(IPlayer& player);
    void park(int playerId);

    PlayerTasks& tasks_;
    rp::infrastructure::SupplyGateway& supply_;
    IVehiclesComponent*& vehicles_;
    Spots& spots_;
    Dialogs& dialogs_;
    Interaction& interaction_;
    Hud& hud_;
    Gps& gps_;
    std::unordered_map<int, int> trucks_;  // player -> vehicle, while driving a load
};

}  // namespace rp::features
