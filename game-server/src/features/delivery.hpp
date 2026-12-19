#pragma once

#include <sdk.hpp>

#include <Server/Components/Pickups/pickups.hpp>
#include <Server/Components/TextLabels/textlabels.hpp>
#include <Server/Components/Vehicles/vehicles.hpp>

#include <functional>
#include <string>
#include <unordered_map>
#include <utility>

#include "domain/text_encoding.hpp"
#include "features/feature.hpp"
#include "features/gps.hpp"
#include "features/hud.hpp"
#include "features/interaction.hpp"
#include "features/progress.hpp"
#include "features/proximity.hpp"
#include "infrastructure/job_gateway.hpp"

namespace rp::features {

/// The courier job: collect at the depot, ride a borrowed moped to the address.
class Delivery final : public Feature {
public:
    Delivery(PlayerTasks& tasks, rp::infrastructure::JobGateway& jobs, IVehiclesComponent*& vehicles,
             IPickupsComponent*& pickups, ITextLabelsComponent*& labels, Interaction& interaction, Hud& hud,
             Gps& gps)
        : tasks_(tasks), jobs_(jobs), vehicles_(vehicles), pickups_(pickups), labels_(labels),
          interaction_(interaction), hud_(hud), gps_(gps) {}

    static Vector3 depot() { return kDepot; }

    /// Whether they have a parcel and a moped right now.
    bool working(int playerId) const { return mopeds_.count(playerId) != 0; }

    /// Told whenever a delivery starts, ends or is dropped.
    void onChange(std::function<void(IPlayer&)> listener) { changed_ = std::move(listener); }

    void attach() override {
        interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
            const bool working = mopeds_.count(player.getID());
            if (!working && atDepot(player)) {
                options.push_back({"Repartir un paquete",
                                   [this](IPlayer& p, rp::core::SessionTicket t) { start(p, t); },
                                   rp::domain::Role::Primary, rp::domain::priority::kJob});
            }
            if (working) {
                options.push_back({"Reparto: marcar la entrega", [this](IPlayer&, rp::core::SessionTicket t) {
                                       resume(t);
                                   }});
                options.push_back({"Reparto: dejarlo", [this](IPlayer& p, rp::core::SessionTicket t) {
                                       cancel(p, t);
                                   }});
            }
        });
        gps_.add([](std::vector<Place>& places) { places.push_back({"Central de reparto", kDepot}); });
    }

    void onTick(TimePoint) override {
        if (signed_ || !pickups_ || !labels_) return;
        signed_ = true;
        pickups_->create(1239, 1, kDepot, 0, true);
        const auto text = rp::domain::utf8ToClient("{F2B134}Central de reparto\n{97A2B6}[Y] Repartir un paquete");
        labels_->create(StringView(text.data(), text.size()), Colour::White(),
                        {kDepot.x, kDepot.y, kDepot.z + 0.6f}, 20.0f, 0, true);
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { park(player.getID()); }

private:
    // Must match DEPOT in the backend, which is what really checks it.
    inline static const Vector3 kDepot{1622.0f, -2324.0f, 13.5f};
    static constexpr int kMoped = 462;

    bool atDepot(IPlayer& player) const {
        return !player.getInterior() && !player.getVirtualWorld() && within(player.getPosition(), kDepot, 6.0f);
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

    void start(IPlayer& player, rp::core::SessionTicket ticket) {
        if (!atDepot(player)) {
            PlayerTasks::fail(player, "Tienes que estar en la central de reparto.");
            return;
        }
        ask(ticket, true, positionOf(player));
    }

    void resume(rp::core::SessionTicket ticket) { ask(ticket, false, {}); }

    /// Takes a new package, or asks again where the current one goes.
    void ask(rp::core::SessionTicket ticket, bool starting, rp::infrastructure::Position at) {
        tasks_.run(ticket,
            [this, starting, who = credentials(ticket), character = characterOf(ticket), at] {
                return jobs_.delivery(starting, who, character, at);
            },
            [this, starting](IPlayer& p, rp::core::SessionTicket t, rp::jobs::DeliveryResponse order) {
                if (order.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::fail(p, order.message() + ".");
                    if (!starting) {  // the order expired
                        park(p.getID());
                        gps_.clear(p);
                        notify(p);
                    }
                    // A package from before reconnecting: pick it up where it was left.
                    if (order.status() == rp::common::STATUS_CODE_ALREADY_EXISTS) {
                        lend(p);
                        resume(t);
                    }
                    return;
                }
                if (starting) lend(p);
                PlayerTasks::say(p, "Entrega en " + order.destination() + ": pagan $" +
                                        std::to_string(order.pay()) + ". Sigue la marca del radar.");
                const auto& to = order.position();
                gps_.guideTo(p, {order.destination(), {to.x(), to.y(), to.z()}},
                             [this, t](IPlayer& arrived) { finish(arrived, t); });
                notify(p);
            });
    }

    void finish(IPlayer& player, rp::core::SessionTicket ticket) {
        if (!tasks_.sessions.find(ticket)) return;
        tasks_.run(ticket,
            [this, who = credentials(ticket), character = characterOf(ticket), at = positionOf(player)] {
                return jobs_.endDelivery(true, who, character, at);
            },
            [this](IPlayer& p, rp::core::SessionTicket, rp::jobs::PayResponse paid) {
                if (paid.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::fail(p, paid.message() + ". Mantén Y para volver a marcar la entrega.");
                    return;
                }
                park(p.getID());
                showCash(p, paid.cash());
                hud_.notice(p, "Entregado: +$" + std::to_string(paid.paid()));
                PlayerTasks::say(p, "Nivel de repartidor: " + std::to_string(paid.level()) +
                                        ". Vuelve a la central por otro paquete.");
                announce(p, paid.progress());
                notify(p);
            });
    }

    void cancel(IPlayer& player, rp::core::SessionTicket ticket) {
        tasks_.run(ticket,
            [this, who = credentials(ticket), character = characterOf(ticket), at = positionOf(player)] {
                return jobs_.endDelivery(false, who, character, at);
            },
            [this](IPlayer& p, rp::core::SessionTicket, rp::jobs::PayResponse) {
                park(p.getID());
                gps_.clear(p);
                PlayerTasks::say(p, "Devolviste el paquete.");
                notify(p);
            });
    }

    void notify(IPlayer& player) {
        if (changed_) changed_(player);
    }

    /// The moped is only lent for the length of a delivery.
    void lend(IPlayer& player) {
        park(player.getID());
        if (!vehicles_) return;
        Vector3 at = player.getPosition();
        at.x += 2.0f;
        IVehicle* moped = vehicles_->create(false, kMoped, at, player.getRotation().ToEuler().z, 3, 3);
        mopeds_[player.getID()] = moped ? moped->getID() : -1;
        if (!moped) return;
        VehicleParams params;
        params.engine = 1;  // engines are started by hand on this server
        moped->setParams(params);
        tasks_.watch(player.getID()).expectMove(Time::now());
        moped->putPlayer(player, 0);
    }

    void park(int playerId) {
        const auto it = mopeds_.find(playerId);
        if (it == mopeds_.end()) return;
        if (vehicles_ && it->second >= 0) vehicles_->release(it->second);
        mopeds_.erase(it);
    }

    PlayerTasks& tasks_;
    rp::infrastructure::JobGateway& jobs_;
    IVehiclesComponent*& vehicles_;
    IPickupsComponent*& pickups_;
    ITextLabelsComponent*& labels_;
    Interaction& interaction_;
    Hud& hud_;
    Gps& gps_;
    std::unordered_map<int, int> mopeds_;  // player -> vehicle, while working
    bool signed_ = false;
    std::function<void(IPlayer&)> changed_;
};

}  // namespace rp::features
