#pragma once

#include <sdk.hpp>

#include <Server/Components/Vehicles/vehicles.hpp>

#include <algorithm>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>

#include "domain/layout.hpp"
#include "domain/offers.hpp"
#include "domain/spot.hpp"
#include "domain/theme.hpp"
#include "features/feature.hpp"
#include "features/gps.hpp"
#include "features/hud.hpp"
#include "features/interaction.hpp"
#include "features/panels.hpp"
#include "features/progress.hpp"
#include "features/proximity.hpp"
#include "features/roleplay_chat.hpp"
#include "features/spots.hpp"
#include "infrastructure/job_gateway.hpp"

namespace rp::features {

/// The courier job: step onto the depot's marker, pick an order, ride a borrowed moped to the address.
class Delivery final : public Feature {
public:
    Delivery(PlayerTasks& tasks, rp::infrastructure::JobGateway& jobs, IVehiclesComponent*& vehicles, Spots& spots,
             Interaction& interaction, Hud& hud, Gps& gps, Panels& panels, RoleplayChat& chat)
        : tasks_(tasks), jobs_(jobs), vehicles_(vehicles), spots_(spots), interaction_(interaction), hud_(hud),
          gps_(gps), panels_(panels), chat_(chat) {}

    static Vector3 depot() { return kDepot; }

    /// Whether they have a parcel and a moped right now.
    bool working(int playerId) const { return mopeds_.count(playerId) != 0; }

    /// Told whenever a delivery starts, ends or is dropped.
    void onChange(std::function<void(IPlayer&)> listener) { changed_ = std::move(listener); }

    void attach() override {
        spots_.set("depot", {{rp::domain::spotText("Central de reparto", "Párate aquí: pedidos y paquetes"), kDepot, 0, 0,
                              1239, 20.0f, 3.0f, 4.5f, "Central de reparto: ver pedidos",
                              [this](IPlayer& p, rp::core::SessionTicket t) { openDepot(p, t); }}});
        interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
            if (!mopeds_.count(player.getID())) return;
            options.push_back({"Reparto: marcar la entrega", [this](IPlayer&, rp::core::SessionTicket t) {
                                   resume(t);
                               }});
            options.push_back({"Reparto: dejarlo", [this](IPlayer& p, rp::core::SessionTicket t) {
                                   cancel(p, t);
                               }});
        });
        gps_.add([](std::vector<Place>& places) { places.push_back({"Central de reparto", kDepot}); });
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override {
        park(player.getID());
        orders_.erase(player.getID());
    }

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

    /// Stepping onto the depot's marker: the orders, or what to do with the one already taken.
    void openDepot(IPlayer& player, rp::core::SessionTicket ticket) {
        if (!atDepot(player)) return;
        if (mopeds_.count(player.getID())) {
            showCurrent(player);
            return;
        }
        tasks_.run(ticket,
            [this, who = credentials(ticket), character = characterOf(ticket), at = positionOf(player)] {
                return jobs_.offers(who, character, at);
            },
            [this](IPlayer& p, rp::core::SessionTicket, rp::jobs::OffersResponse offers) {
                if (offers.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::fail(p, offers.message() + ".");
                    return;
                }
                if (atDepot(p)) showOffers(p, offers);
            });
    }

    static constexpr std::size_t kMaxOffers = 3;

    void showOffers(IPlayer& player, const rp::jobs::OffersResponse& offers) {
        namespace theme = rp::domain::theme;
        namespace screen = rp::domain::screen;
        const rp::domain::Rect w = screen::kDepot;
        const long long slot = offers.slot();
        panels_.show(player, [&](Panels::Canvas& canvas) {
            canvas.window(w, "CENTRAL DE REPARTO", [this](IPlayer& p, rp::core::SessionTicket) { panels_.close(p); });
            if (offers.simple() || offers.offers_size() == 0) {
                const Click first = [this](IPlayer& p, rp::core::SessionTicket t) {
                    panels_.close(p);
                    start(p, t, 0, 0);
                };
                canvas.text({w.x + 10.0f, w.y + 34.0f}, "Tu primer reparto: un paquete a la dirección", 1.0f, theme::kText);
                canvas.text({w.x + 10.0f, w.y + 48.0f}, "más cercana. Te prestan una moto para ir.", 1.0f, theme::kText);
                canvas.button({w.x + w.w / 2.0f - 70.0f, w.y + 80.0f, 140.0f, 26.0f}, "EMPEZAR", theme::kGold,
                              theme::kPanel, first);
                return;
            }
            canvas.text({w.x + 8.0f, w.y + 23.0f}, "Pedidos nuevos en " + rp::domain::clockText(offers.seconds_left()),
                        0.8f, theme::kMuted);
            for (int i = 0; i < offers.offers_size() && i < static_cast<int>(kMaxOffers); ++i) {
                const auto& o = offers.offers(i);
                rp::domain::OfferInfo info{o.kind(), o.kind_name(), {o.stops().begin(), o.stops().end()}, o.metres(), o.pay()};
                const Click choose = [this, slot, n = i + 1](IPlayer& p, rp::core::SessionTicket t) {
                    panels_.close(p);
                    start(p, t, n, slot);
                };
                if (!canvas.graphic()) {
                    canvas.row(rp::domain::offerRow(info), choose);
                    continue;
                }
                const rp::domain::Rect c = screen::offerCard(static_cast<std::size_t>(i));
                canvas.box(c, theme::kCard, choose);
                canvas.box({c.x, c.y, 2.0f, c.h}, theme::kGold);
                const std::string note = rp::domain::kindNote(info.kind);
                canvas.text({c.x + 8.0f, c.y + 4.0f}, theme::fit(info.kindName, 22), 1.0f, theme::kText);
                canvas.text({c.x + 8.0f, c.y + 20.0f}, theme::fit(rp::domain::offerDetail(info), 44), 0.8f, theme::kMuted);
                if (!note.empty()) {
                    canvas.text({c.x + c.w - 8.0f, c.y + 4.0f}, theme::fit(note, 22), 0.75f, theme::kMuted,
                                TextDrawAlignment_Right);
                }
                canvas.text({c.x + c.w - 8.0f, c.y + 20.0f}, "$" + std::to_string(info.pay), 1.0f, theme::kGold,
                            TextDrawAlignment_Right);
            }
        });
    }

    /// Already carrying something: mark it again or give it up.
    void showCurrent(IPlayer& player) {
        namespace theme = rp::domain::theme;
        const rp::domain::Rect w = rp::domain::screen::kDepot;
        const Click mark = [this](IPlayer& p, rp::core::SessionTicket t) {
            panels_.close(p);
            resume(t);
        };
        const Click drop = [this](IPlayer& p, rp::core::SessionTicket t) {
            panels_.close(p);
            cancel(p, t);
        };
        panels_.show(player, [&](Panels::Canvas& canvas) {
            canvas.window(w, "CENTRAL DE REPARTO", [this](IPlayer& p, rp::core::SessionTicket) { panels_.close(p); });
            canvas.text({w.x + 10.0f, w.y + 34.0f}, "Ya llevas un paquete.", 1.0f, theme::kText);
            canvas.button({w.x + 20.0f, w.y + 70.0f, 130.0f, 26.0f}, "MARCAR", theme::kGold, theme::kPanel, mark);
            canvas.button({w.x + w.w - 150.0f, w.y + 70.0f, 130.0f, 26.0f}, "DEJARLO", theme::kCard, theme::kText, drop);
        });
    }

    /// `offer` 1 to 3 from the window (with the slot it was shown in); 0 takes a normal parcel.
    void start(IPlayer& player, rp::core::SessionTicket ticket, int offer, long long slot) {
        if (!atDepot(player)) {
            PlayerTasks::fail(player, "Tienes que estar en la central de reparto.");
            return;
        }
        ask(ticket, true, positionOf(player), offer, slot);
    }

    void resume(rp::core::SessionTicket ticket) { ask(ticket, false, {}); }

    /// Takes a new package, or asks again where the current one goes.
    void ask(rp::core::SessionTicket ticket, bool starting, rp::infrastructure::Position at, int offer = 0,
             long long slot = 0) {
        tasks_.run(ticket,
            [this, starting, who = credentials(ticket), character = characterOf(ticket), at, offer, slot] {
                return jobs_.delivery(starting, who, character, at, offer, slot);
            },
            [this, starting](IPlayer& p, rp::core::SessionTicket t, rp::jobs::DeliveryResponse order) {
                if (order.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::fail(p, order.message() + ".");
                    if (!starting) {  // the order expired
                        park(p.getID());
                        orders_.erase(p.getID());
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
                if (starting) {
                    lend(p);
                    chat_.act(p, "mete el paquete en la moto");
                }
                orders_[p.getID()] = {order.kind(), std::max(1, order.leg()), std::max(1, order.legs())};
                PlayerTasks::say(p, rp::domain::orderText(order.kind(), order.destination(), order.pay(), order.leg(),
                                                           order.legs(), order.rush_seconds_left()));
                const auto& to = order.position();
                gps_.guideTo(p, {order.destination(), {to.x(), to.y(), to.z()}},
                             [this, t](IPlayer& arrived) { finish(arrived, t); });
                notify(p);
            });
    }

    /// Arriving finishes the stop by itself. A route has more of them; only the last one pays.
    void finish(IPlayer& player, rp::core::SessionTicket ticket) {
        if (!tasks_.sessions.find(ticket)) return;
        tasks_.run(ticket,
            [this, who = credentials(ticket), character = characterOf(ticket), at = positionOf(player)] {
                // Nothing here tracks knocks to the parcel yet: it always arrives as new.
                return jobs_.endDelivery(true, who, character, at, kPristine);
            },
            [this, ticket](IPlayer& p, rp::core::SessionTicket, rp::jobs::PayResponse paid) {
                if (paid.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::fail(p, paid.message() + ". Mantén Y para volver a marcar la entrega.");
                    return;
                }
                if (paid.more()) {
                    Order& order = orders_[p.getID()];
                    order.leg = std::min(order.legs, order.leg + 1);
                    chat_.act(p, "entrega un paquete");
                    PlayerTasks::say(p, "Parada " + std::to_string(order.leg) + " de " + std::to_string(order.legs) + ": " +
                                            paid.destination() + ". Sigue la marca del radar.");
                    const auto& to = paid.position();
                    gps_.guideTo(p, {paid.destination(), {to.x(), to.y(), to.z()}},
                                 [this, ticket](IPlayer& arrived) { finish(arrived, ticket); });
                    return;
                }
                park(p.getID());
                orders_.erase(p.getID());
                showCash(p, paid.cash());
                chat_.act(p, "entrega un paquete");
                hud_.notice(p, "Entregado: +$" + std::to_string(paid.paid()));
                if (!paid.phrase().empty()) PlayerTasks::say(p, "«" + paid.phrase() + "»", rp::domain::theme::kMuted);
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
                orders_.erase(p.getID());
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
