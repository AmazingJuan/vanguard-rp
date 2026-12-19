#pragma once

#include <sdk.hpp>

#include <Server/Components/Vehicles/vehicles.hpp>

#include <string>
#include <unordered_map>

#include "domain/spot.hpp"
#include "features/dialogs.hpp"
#include "features/feature.hpp"
#include "features/gps.hpp"
#include "features/hud.hpp"
#include "features/interaction.hpp"
#include "features/progress.hpp"
#include "features/proximity.hpp"
#include "features/spots.hpp"
#include "infrastructure/supply_gateway.hpp"

namespace rp::features {

/// The food warehouse: step onto its marker to pack crates, or to drive a truckload to the shop that needs it.
class Freight final : public Feature, public PlayerTextEventHandler {
public:
    Freight(PlayerTasks& tasks, rp::infrastructure::SupplyGateway& supply, IVehiclesComponent*& vehicles, Spots& spots,
            Dialogs& dialogs, Interaction& interaction, Hud& hud, Gps& gps)
        : tasks_(tasks), supply_(supply), vehicles_(vehicles), spots_(spots), dialogs_(dialogs),
          interaction_(interaction), hud_(hud), gps_(gps) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
        spots_.set("warehouse", {{rp::domain::spotText("Almacén de alimentos", "Párate aquí: cajas y cargamentos"), kWarehouse, 0, 0,
                                  1239, 20.0f, 3.0f, 4.5f, "Almacén de alimentos: ver opciones",
                                  [this](IPlayer& p, rp::core::SessionTicket t) { openWarehouse(p, t); }}});
        interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
            if (atWarehouse(player)) {
                // The marker opens its window once; packing is done over and over, so a tap repeats it.
                options.push_back({"Preparar una caja", [this](IPlayer& p, rp::core::SessionTicket t) { pack(p, t); },
                                   rp::domain::Role::Primary, rp::domain::priority::kJob});
            }
            if (!trucks_.count(player.getID())) return;
            options.push_back({"Cargamento: marcar la tienda", [this](IPlayer&, rp::core::SessionTicket t) {
                                   ask(t, false, {});
                               }});
            options.push_back({"Cargamento: dejarlo", [this](IPlayer& p, rp::core::SessionTicket t) {
                                   cancel(p, t);
                               }});
        });
        gps_.add([](std::vector<Place>& places) { places.push_back({"Almacén de alimentos", kWarehouse}); });
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
    }

    bool onPlayerCommandText(IPlayer& player, StringView message) override {
        if (std::string_view(message.data(), message.size()) != "/caja") return false;
        const auto ticket = tasks_.inWorld(player.getID());
        if (ticket) pack(player, *ticket);
        return true;
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { park(player.getID()); }

private:
    /// Its two jobs, in a window; with a load already out, only the crates.
    void openWarehouse(IPlayer& player, rp::core::SessionTicket) {
        if (!atWarehouse(player)) return;
        std::vector<std::string> rows{"Preparar una caja de comida"};
        const bool driving = trucks_.count(player.getID()) > 0;
        if (!driving) rows.push_back("Llevar comida a una tienda");
        dialogs_.list(player, "Almacén de alimentos", rows,
                      [this](IPlayer& p, rp::core::SessionTicket t, const DialogReply& reply) {
                          if (reply.item == 0) pack(p, t);
                          else if (reply.item == 1) start(p, t);
                      });
    }

    // Must match WAREHOUSE in the backend, which is what really checks it.
    inline static const Vector3 kWarehouse{2786.0f, -2417.5f, 13.6f};
    static constexpr int kTruck = 414;  // Mule

    static bool atWarehouse(IPlayer& player) {
        return !player.getInterior() && !player.getVirtualWorld() && within(player.getPosition(), kWarehouse, 6.0f) &&
               player.getState() == PlayerState_OnFoot;
    }

    static rp::infrastructure::Position positionOf(IPlayer& player) {
        const Vector3 at = player.getPosition();
        return {at.x, at.y, at.z};
    }

    rp::domain::Credentials credentials(rp::core::SessionTicket ticket) {
        const auto* s = tasks_.sessions.find(ticket);
        return {s->accountId(), s->sessionToken()};
    }

    std::string characterOf(rp::core::SessionTicket ticket) {
        return tasks_.sessions.find(ticket)->characterId();
    }

    void pack(IPlayer& player, rp::core::SessionTicket ticket) {
        if (!atWarehouse(player)) {
            PlayerTasks::fail(player, "Las cajas se preparan a pie en el almacén de alimentos (/gps).");
            return;
        }
        tasks_.run(ticket,
            [this, who = credentials(ticket), character = characterOf(ticket), at = positionOf(player)] {
                return supply_.harvest(who, character, at);
            },
            [this](IPlayer& p, rp::core::SessionTicket, rp::supply::HarvestResponse packed) {
                if (packed.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::fail(p, packed.message() + ".");
                    return;
                }
                showCash(p, packed.cash());
                hud_.notice(p, "Caja lista: +$" + std::to_string(packed.paid()) + " (hay " +
                                   std::to_string(packed.stock()) + " en el almacén)");
                announce(p, packed.progress());
            });
    }

    void start(IPlayer& player, rp::core::SessionTicket ticket) {
        if (!atWarehouse(player)) {
            PlayerTasks::fail(player, "Tienes que estar en el almacén de alimentos.");
            return;
        }
        ask(ticket, true, positionOf(player));
    }

    /// Takes a new load, or asks again where the current one goes.
    void ask(rp::core::SessionTicket ticket, bool starting, rp::infrastructure::Position at) {
        tasks_.run(ticket,
            [this, starting, who = credentials(ticket), character = characterOf(ticket), at] {
                return supply_.freight(starting, who, character, at);
            },
            [this, starting](IPlayer& p, rp::core::SessionTicket t, rp::supply::FreightResponse order) {
                if (order.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::fail(p, order.message() + ".");
                    if (!starting) {  // it expired
                        park(p.getID());
                        gps_.clear(p);
                    }
                    // A load from before reconnecting: pick it up where it was left.
                    if (order.status() == rp::common::STATUS_CODE_ALREADY_EXISTS) {
                        lend(p);
                        ask(t, false, {});
                    }
                    return;
                }
                if (starting) lend(p);
                PlayerTasks::say(p, "Lleva " + std::to_string(order.units()) + " raciones a " + order.destination() +
                                        ": pagan $" + std::to_string(order.pay()) + ".");
                const auto& to = order.position();
                gps_.guideTo(p, {order.destination(), {to.x(), to.y(), to.z()}},
                             [this, t](IPlayer& arrived) { finish(arrived, t); });
            });
    }

    void finish(IPlayer& player, rp::core::SessionTicket ticket) {
        if (!tasks_.sessions.find(ticket)) return;
        tasks_.run(ticket,
            [this, who = credentials(ticket), character = characterOf(ticket), at = positionOf(player)] {
                return supply_.endFreight(true, who, character, at);
            },
            [this](IPlayer& p, rp::core::SessionTicket, rp::supply::FreightPayResponse paid) {
                if (paid.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::fail(p, paid.message() + ". Mantén Y para volver a marcar la tienda.");
                    return;
                }
                park(p.getID());
                showCash(p, paid.cash());
                hud_.notice(p, "Tienda abastecida: +$" + std::to_string(paid.paid()));
                PlayerTasks::say(p, "Nivel de transportista: " + std::to_string(paid.level()) + ".");
                announce(p, paid.progress());
            });
    }

    void cancel(IPlayer& player, rp::core::SessionTicket ticket) {
        tasks_.run(ticket,
            [this, who = credentials(ticket), character = characterOf(ticket), at = positionOf(player)] {
                return supply_.endFreight(false, who, character, at);
            },
            [this](IPlayer& p, rp::core::SessionTicket, rp::supply::FreightPayResponse) {
                park(p.getID());
                gps_.clear(p);
                PlayerTasks::say(p, "Dejaste el cargamento.");
            });
    }

    /// The truck is only lent for the length of a trip.
    void lend(IPlayer& player) {
        park(player.getID());
        if (!vehicles_) return;
        Vector3 at = player.getPosition();
        at.x += 4.0f;
        IVehicle* truck = vehicles_->create(false, kTruck, at, player.getRotation().ToEuler().z, 1, 1);
        trucks_[player.getID()] = truck ? truck->getID() : -1;
        if (!truck) return;
        VehicleParams params;
        params.engine = 1;  // engines are started by hand on this server
        truck->setParams(params);
        tasks_.watch(player.getID()).expectMove(Time::now());
        truck->putPlayer(player, 0);
    }

    void park(int playerId) {
        const auto it = trucks_.find(playerId);
        if (it == trucks_.end()) return;
        if (vehicles_ && it->second >= 0) vehicles_->release(it->second);
        trucks_.erase(it);
    }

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
