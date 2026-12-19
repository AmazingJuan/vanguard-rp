#pragma once

#include <sdk.hpp>

#include <Server/Components/Vehicles/vehicles.hpp>

#include <algorithm>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>

#include "core/session_registry.hpp"
#include "domain/character.hpp"
#include "domain/layout.hpp"
#include "domain/offers.hpp"
#include "domain/spot.hpp"
#include "domain/theme.hpp"
#include "features/feature.hpp"
#include "infrastructure/job_gateway.hpp"
#include "jobs/jobs.pb.h"

namespace rp::core {
class PlayerSession;
}

namespace rp::features {

class Gps;
class Hud;
class Interaction;
class Panels;
class PlayerTasks;
class RoleplayChat;
class Spots;

/// The courier job: press F at the depot's marker, pick an order, ride a borrowed moped to the address.
class Delivery final : public Feature {
public:
    Delivery(PlayerTasks& tasks, rp::infrastructure::JobGateway& jobs, IVehiclesComponent*& vehicles, Spots& spots,
             Interaction& interaction, Hud& hud, Gps& gps, Panels& panels, RoleplayChat& chat);

    static Vector3 depot() { return kDepot; }

    /// Whether they have a parcel and a moped right now.
    bool working(int playerId) const { return mopeds_.count(playerId) != 0; }

    /// Told whenever a delivery starts, ends or is dropped.
    void onChange(std::function<void(IPlayer&)> listener) { changed_ = std::move(listener); }

    void attach() override;
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override;

private:
    // Must match DEPOT in the backend, which is what really checks it.
    inline static const Vector3 kDepot{1622.0f, -2324.0f, 13.5f};
    static constexpr int kMoped = 462;
    static constexpr int kPristine = 100;

    /// Where a person is in the order they carry.
    struct Order {
        std::string kind;
        int leg = 1, legs = 1;
    };

    bool atDepot(IPlayer& player) const;
    static rp::infrastructure::Position positionOf(IPlayer& player);
    rp::domain::Credentials credentials(rp::core::SessionTicket ticket);
    std::string characterOf(rp::core::SessionTicket ticket);

    /// Stepping onto the depot's marker: the orders, or what to do with the one already taken.
    void openDepot(IPlayer& player, rp::core::SessionTicket ticket);

    static constexpr std::size_t kMaxOffers = 3;

    void showOffers(IPlayer& player, const rp::jobs::OffersResponse& offers);

    /// Already carrying something: mark it again or give it up.
    void showCurrent(IPlayer& player);

    /// `offer` 1 to 3 from the window (with the slot it was shown in); 0 takes a normal parcel.
    void start(IPlayer& player, rp::core::SessionTicket ticket, int offer, long long slot);

    void resume(rp::core::SessionTicket ticket) { ask(ticket, false, {}); }

    /// Takes a new package, or asks again where the current one goes.
    void ask(rp::core::SessionTicket ticket, bool starting, rp::infrastructure::Position at, int offer = 0,
             long long slot = 0);

    /// Arriving finishes the stop by itself. A route has more of them; only the last one pays.
    void finish(IPlayer& player, rp::core::SessionTicket ticket);
    void cancel(IPlayer& player, rp::core::SessionTicket ticket);
    void notify(IPlayer& player);

    /// The moped is only lent for the length of a delivery.
    void lend(IPlayer& player);
    void park(int playerId);

    PlayerTasks& tasks_;
    rp::infrastructure::JobGateway& jobs_;
    IVehiclesComponent*& vehicles_;
    Spots& spots_;
    Interaction& interaction_;
    Hud& hud_;
    Gps& gps_;
    Panels& panels_;
    RoleplayChat& chat_;
    std::unordered_map<int, int> mopeds_;  // player -> vehicle, while working
    std::unordered_map<int, Order> orders_;
    std::function<void(IPlayer&)> changed_;
};

}  // namespace rp::features
