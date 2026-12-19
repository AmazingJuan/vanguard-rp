#pragma once

#include <sdk.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "domain/item.hpp"
#include "domain/layout.hpp"
#include "domain/spot.hpp"
#include "domain/theme.hpp"
#include "features/dialogs.hpp"
#include "features/gps.hpp"
#include "features/hud.hpp"
#include "features/item_grid.hpp"
#include "features/personal_window.hpp"
#include "features/progress.hpp"
#include "features/proximity.hpp"
#include "features/roleplay_chat.hpp"
#include "features/spots.hpp"
#include "features/vehicles.hpp"

namespace rp::features {

/// Vehicles: their card (a section of the N window), and the dealer and the tow depot (and the pumps and
/// workshops) as places on the map.
class VehicleMenu final : public Feature {
public:
    VehicleMenu(PlayerTasks& tasks, rp::infrastructure::VehicleGateway& gateway, Vehicles& vehicles, Spots& spots,
                Dialogs& dialogs, Hud& hud, Gps& gps, RoleplayChat& chat, PersonalWindow& personal)
        : tasks_(tasks), gateway_(gateway), vehicles_(vehicles), spots_(spots), dialogs_(dialogs), hud_(hud),
          gps_(gps), chat_(chat), personal_(personal) {}

    void attach() override {
        // The N key lands here at a vehicle's wheel or next to one; far from all of them it opens the bag.
        personal_.add({"vehicle", "Vehículo", 30,
                       [this](IPlayer& p, rp::core::SessionTicket t) { return vehicleAt(p) || !mine(t).empty(); },
                       [this](IPlayer& p, rp::core::SessionTicket t) {
                           if (const int id = vehicleAt(p)) showCard(p, t, id);
                           else showMine(p, t, 0);
                       }});
        personal_.landing([this](IPlayer& p, rp::core::SessionTicket) -> std::string {
            return vehicleAt(p) ? "vehicle" : "";
        });
        gps_.add([this](std::vector<Place>& places) {
            for (const auto& place : vehicles_.places()) {
                places.push_back({place.name(), Vehicles::vectorOf(place.position()), modelOfPlace(static_cast<int>(place.kind()))});
            }
        });
    }

    /// The places go up once the backend has said where they are.
    void onTick(TimePoint) override {
        if (signed_ || vehicles_.places().empty()) return;
        signed_ = true;
        std::vector<Spots::Def> defs;
        for (const auto& place : vehicles_.places()) {
            Spots::Def def;
            def.position = Vehicles::vectorOf(place.position());
            const auto kind = static_cast<rp::domain::PlaceKind>(place.kind());
            if (kind == rp::domain::PlaceKind::Dealer) {
                def.label = rp::domain::spotText(place.name(), "[F] Ver vehículos");
                def.action = "Ver vehículos";
                def.use = [this](IPlayer& p, rp::core::SessionTicket) { showroom(p); };
            } else if (kind == rp::domain::PlaceKind::Depot) {
                def.label = rp::domain::spotText(place.name(), "[F] Recuperar vehículo");
                def.action = "Recuperar vehículo";
                def.use = [this](IPlayer& p, rp::core::SessionTicket t) { depotWindow(p, t); };
            } else {
                def.label = rp::domain::spotText(place.name(), "Con tu vehículo al lado: N");
            }
            defs.push_back(std::move(def));
        }
        spots_.set("vehicles", std::move(defs));
    }

private:
    std::vector<int> mine(rp::core::SessionTicket ticket) {
        const std::string character = tasks_.sessions.find(ticket)->characterId();
        std::vector<int> ids;
        for (const auto& [id, entry] : vehicles_.all()) {
            if (entry.data.owner_id() == character) ids.push_back(id);
        }
        return ids;
    }

    rp::infrastructure::VehicleTarget target(IPlayer& player, rp::core::SessionTicket ticket, int id) {
        const auto* session = tasks_.sessions.find(ticket);
        rp::infrastructure::VehicleTarget t;
        t.who = {session->accountId(), session->sessionToken()};
        t.characterId = session->characterId();
        t.vehicleId = id;
        const Vector3 at = player.getPosition();
        // Inside a building nobody is next to a vehicle: send nowhere.
        if (!player.getInterior() && !player.getVirtualWorld()) {
            t.at.set_x(at.x);
            t.at.set_y(at.y);
            t.at.set_z(at.z);
        }
        t.present = vehicles_.stateOf(id, t.state);
        return t;
    }

    /// The vehicle whose card the N key shows: the one at whose wheel the person is, or the nearest on foot.
    int vehicleAt(IPlayer& player) {
        if (player.getState() == PlayerState_Driver) return vehicles_.drivenBy(player);
        return vehicles_.nearest(player);
    }

    static const rp::vehicles::VehicleOption* optionOf(const rp::vehicles::DescribeVehicleResponse& menu,
                                                       rp::domain::VehicleAction action) {
        for (const auto& o : menu.options()) {
            if (static_cast<rp::domain::VehicleAction>(o.action()) == action) return &o;
        }
        return nullptr;
    }

    /// Asks the backend what can be done and paints the card.
    void showCard(IPlayer& player, rp::core::SessionTicket ticket, int id) {
        tasks_.run(ticket,
            [this, t = target(player, ticket, id)] { return gateway_.describe(t); },
            [this, id](IPlayer& p, rp::core::SessionTicket, rp::vehicles::DescribeVehicleResponse menu) {
                if (menu.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::fail(p, menu.message() + ".");
                    return;
                }
                paintCard(p, id, menu, "");
            });
    }

    /// Shows the window again with the card, if the person still wants it; used after what changes it.
    void refreshCard(IPlayer& player, rp::core::SessionTicket ticket, int id, bool reopen) {
        if (reopen) personal_.want(player, "vehicle");
        if (personal_.shows(player, "vehicle") || reopen) showCard(player, ticket, id);
    }

    static void fact(Panels::Canvas& canvas, float y, const std::string& text, float size, std::uint32_t colour) {
        const auto at = rp::domain::screen::vehicleFacts();
        if (canvas.graphic()) canvas.text({at.x, at.y + y}, text, size, colour);
        else canvas.row(text, [](IPlayer&, rp::core::SessionTicket) {});
    }

    static void bar(Panels::Canvas& canvas, float y, int percent, std::uint32_t colour) {
        if (!canvas.graphic()) return;
        namespace theme = rp::domain::theme;
        const auto at = rp::domain::screen::vehicleFacts();
        const float x = at.x + 120.0f, w = 140.0f;
        canvas.box({x, at.y + y + 3.0f, w, 4.0f}, theme::kPanel);
        if (percent > 0) {
            canvas.box({x, at.y + y + 3.0f, std::max(1.0f, w * static_cast<float>(std::min(percent, 100)) / 100.0f), 4.0f},
                       colour);
        }
    }

    /// The card: what it is and how it is, and every button, the ones that cannot be used in grey. Touching
    /// one of those says why on the line under the second row. Every datum and button goes through `canvas`.
    void paintCard(IPlayer& player, int id, const rp::vehicles::DescribeVehicleResponse& menu,
                   const std::string& reason) {
        namespace theme = rp::domain::theme;
        namespace screen = rp::domain::screen;
        using rp::domain::VehicleAction;
        using rp::domain::Part;
        const bool known = menu.owned() || menu.has_key();
        const auto wheel = vehicles_.wheelOf(player, id);
        const auto me = tasks_.inWorld(player.getID());
        const bool lonely = !me || mine(*me).empty();
        personal_.show(player, "vehicle", [&](Panels::Canvas& canvas) {
            if (canvas.graphic()) {
                const auto it = vehicles_.all().find(id);
                const int colour = it == vehicles_.all().end() ? 1 : it->second.data.colour();
                canvas.model(screen::vehiclePortrait(), menu.model(), theme::kCard, menu.name(), {}, 1.0f, colour);
            }
            fact(canvas, 0.0f, menu.name(), 1.2f, theme::kText);
            const std::string owner = menu.owned() ? "Tuyo" : menu.has_key() ? "Tienes llave" : "";
            const std::string shut = menu.locked() ? "Cerrado" : "Abierto";
            fact(canvas, 14.0f, owner.empty() ? shut + ", no es tuyo" : owner + " - " + shut, 0.95f, theme::kMuted);
            if (known) {
                const int percent = menu.tank() > 0.0f ? static_cast<int>(100.0f * menu.fuel() / menu.tank()) : 0;
                fact(canvas, 27.0f, rp::domain::fuelText(menu.fuel(), menu.tank()), 0.95f, theme::kText);
                bar(canvas, 27.0f, percent, theme::kGold);
                fact(canvas, 39.0f, "Estado " + std::to_string(menu.condition()) + " %", 0.95f, theme::kText);
                bar(canvas, 39.0f, menu.condition(), menu.condition() < 35 ? theme::kDanger : theme::kGood);
                fact(canvas, 51.0f,
                     "Maletero " + std::to_string(menu.trunk_used()) + " / " + std::to_string(menu.trunk_capacity()),
                     0.95f, theme::kText);
            }
            if (menu.owned()) {
                std::string keys;
                for (const auto& name : menu.key_names()) keys += (keys.empty() ? "" : ", ") + name;
                fact(canvas, 63.0f, "Llaves: " + (keys.empty() ? std::string("ninguna copia") : keys), 0.95f,
                     theme::kMuted);
            }

            const auto put = [&](std::size_t slot, const std::string& label, const std::string& denied, Click run) {
                const bool off = !denied.empty();
                Click click = off ? Click([this, id, menu, denied](IPlayer& p, rp::core::SessionTicket) {
                                        paintCard(p, id, menu, denied);
                                    })
                                  : std::move(run);
                canvas.button(screen::vehicleButton(slot),
                              canvas.graphic() ? theme::fit(label, screen::kVehicleChars)
                                               : (off ? label + " (" + denied + ")" : label),
                              off ? theme::kCard : theme::kCardChosen, off ? theme::kMuted : theme::kText,
                              std::move(click));
            };
            // By hand, and only at the wheel with the key: the game's own, not saved.
            const std::array<Part, 3> parts{Part::Engine, Part::Lights, Part::Bonnet};
            for (std::size_t i = 0; i < parts.size(); ++i) {
                const Part part = parts[i];
                const bool on = vehicles_.isOn(id, part);
                put(i, rp::domain::partLabel(part, on), rp::domain::partDenial(part, wheel, !on),
                    [this, id, menu, part](IPlayer& p, rp::core::SessionTicket) {
                        paintCard(p, id, menu, vehicles_.switchPart(p, id, part));
                    });
            }
            const auto server = [&](std::size_t slot, VehicleAction action) {
                const auto* o = optionOf(menu, action);
                if (!o) return;
                const rp::domain::VehicleOption option{action, o->amount()};
                put(slot, rp::domain::vehicleButtonLabel(option), o->denied(),
                    [this, id, option](IPlayer& p, rp::core::SessionTicket t) { choose(p, t, id, option, true); });
            };
            server(3, menu.locked() ? VehicleAction::Unlock : VehicleAction::Lock);
            server(4, VehicleAction::Trunk);
            server(5, VehicleAction::Refuel);
            server(6, VehicleAction::Repair);
            server(7, VehicleAction::GiveKey);
            const auto entry = vehicles_.all().find(id);
            const bool away = entry != vehicles_.all().end() && entry->second.data.impounded();
            put(8, "Marcar en GPS", !menu.owned() ? "No es tuyo" : away ? "Está en el depósito municipal" : "",
                [this, id](IPlayer& p, rp::core::SessionTicket) { locate(p, id); });
            server(9, VehicleAction::ChangeLocks);
            server(10, VehicleAction::Sell);
            put(11, "Mis vehículos >", lonely ? "No tienes vehículos" : "",
                [this](IPlayer& p, rp::core::SessionTicket t) { showMine(p, t, 0); });
            if (!reason.empty()) {
                const auto at = screen::vehicleReason();
                canvas.heading({at.x + 2.0f, at.y}, reason, 0.95f, theme::kDanger);
            }
        });
    }

    /// Asks for whatever else the chosen action needs.
    /// From the card (`window`), what needs a dialog first closes the window, and the card comes back after.
    void choose(IPlayer& player, rp::core::SessionTicket ticket, int id, const rp::domain::VehicleOption& option,
                bool window = false) {
        using rp::domain::VehicleAction;
        switch (option.action) {
            case VehicleAction::Trunk:
                if (window) personal_.close(player);
                trunk(player, ticket, id);
                break;
            case VehicleAction::Refuel:
            case VehicleAction::Repair:
            case VehicleAction::ChangeLocks:
            case VehicleAction::Sell:
            case VehicleAction::Tow:
                if (window) personal_.close(player);
                dialogs_.confirm(player, "Confirmar", "¿" + rp::domain::vehicleActionLabel(option) + "?",
                                 [this, id, option, window](IPlayer& p, rp::core::SessionTicket t, const DialogReply&) {
                                     use(p, t, id, option, {}, window ? Back::Reopen : Back::No);
                                 });
                break;
            case VehicleAction::GiveKey: {
                const auto people = neighbours(tasks_, player);
                if (people.empty()) {
                    PlayerTasks::fail(player, "No hay nadie a tu lado.");
                    return;
                }
                std::vector<std::string> rows;
                for (const auto& n : people) rows.push_back(n.name);
                if (window) personal_.close(player);
                dialogs_.list(player, "Dar una llave a", rows,
                              [this, id, option, people, window](IPlayer& p, rp::core::SessionTicket t,
                                                                 const DialogReply& reply) {
                                  if (reply.item < 0 || static_cast<std::size_t>(reply.item) >= people.size()) return;
                                  const auto* other = tasks_.sessions.find(people[reply.item].ticket);
                                  if (!other) {
                                      PlayerTasks::say(p, people[reply.item].name + " ya se desconectó.");
                                      return;
                                  }
                                  use(p, t, id, option, other->characterId(), window ? Back::Reopen : Back::No);
                              });
                break;
            }
            default:
                use(player, ticket, id, option, {}, window ? Back::Refresh : Back::No);
        }
    }

    /// What the card does once an action is over: nothing, update itself if still on screen, or come back.
    enum class Back { No, Refresh, Reopen };

    void use(IPlayer& player, rp::core::SessionTicket ticket, int id, const rp::domain::VehicleOption& option,
             const std::string& targetId = {}, Back back = Back::No) {
        using rp::domain::VehicleAction;
        // Nobody sells or tows a car with people in it.
        if ((option.action == VehicleAction::Sell || option.action == VehicleAction::Tow) && vehicles_.occupied(id)) {
            PlayerTasks::fail(player, "Hay alguien dentro.");
            if (back == Back::Reopen) refreshCard(player, ticket, id, true);
            return;
        }
        const bool moves = option.action == VehicleAction::Repair || option.action == VehicleAction::Tow;
        tasks_.run(ticket,
            [this, t = target(player, ticket, id), option, targetId] {
                return gateway_.use(t, option.action, targetId, option.amount);
            },
            [this, moves, id, back, repair = option.action == VehicleAction::Repair](
                IPlayer& p, rp::core::SessionTicket t, rp::vehicles::VehicleResult result) {
                settle(p, result, moves);
                const bool ok = result.status() == rp::common::STATUS_CODE_OK;
                if (repair && ok) chat_.act(p, "repara el vehículo");
                if (back == Back::No) return;
                if (ok && result.removed_id()) {  // sold: the card has nothing left to show
                    personal_.want(p, "vehicle");
                    if (!mine(t).empty()) showMine(p, t, 0);
                    else personal_.close(p);
                    return;
                }
                refreshCard(p, t, id, back == Back::Reopen);
            });
    }

    /// Money, message and whatever changed in the world.
    void settle(IPlayer& player, const rp::vehicles::VehicleResult& result, bool place) {
        if (result.status() != rp::common::STATUS_CODE_OK) {
            PlayerTasks::fail(player, result.message() + ".");
            return;
        }
        if (result.has_vehicle()) vehicles_.apply(result.vehicle(), place);
        if (result.removed_id()) vehicles_.remove(result.removed_id());
        if (!result.message().empty()) hud_.notice(player, result.message());
        player.resetMoney();
        player.giveMoney(static_cast<int>(result.cash()));
        announce(player, result.progress());
    }

    void showroom(IPlayer& player) {
        const std::vector<rp::vehicles::Model> models = vehicles_.catalogue();
        std::vector<std::string> rows;
        for (const auto& m : models) rows.push_back(m.name() + " - $" + std::to_string(m.price()));
        dialogs_.list(player, "Concesionario", rows,
                      [this, models](IPlayer& p, rp::core::SessionTicket, const DialogReply& reply) {
                          if (reply.item < 0 || static_cast<std::size_t>(reply.item) >= models.size()) return;
                          const auto model = models[reply.item];
                          dialogs_.confirm(p, "Confirmar",
                                           "¿Comprar " + model.name() + " por $" + std::to_string(model.price()) + "?",
                                           [this, key = model.key()](IPlayer& buyer, rp::core::SessionTicket t,
                                                                     const DialogReply&) { buy(buyer, t, key); });
                      });
    }

    void buy(IPlayer& player, rp::core::SessionTicket ticket, const std::string& key) {
        tasks_.run(ticket,
            [this, t = target(player, ticket, 0), key] { return gateway_.buy(t, key); },
            [this](IPlayer& p, rp::core::SessionTicket, rp::vehicles::VehicleResult result) {
                settle(p, result, true);
                if (result.has_vehicle()) {
                    gps_.guideTo(p, {result.vehicle().name(),
                                     Vehicles::vectorOf(result.vehicle().state().position())});
                }
            });
    }

    std::vector<std::string> describeMine(const std::vector<int>& ids) const {
        std::vector<std::string> rows;
        for (int id : ids) {
            const auto& data = vehicles_.all().at(id).data;
            rows.push_back(data.name() + (data.impounded() ? " (destrozado)" : ""));
        }
        return rows;
    }

    void depotWindow(IPlayer& player, rp::core::SessionTicket ticket) {
        const auto ids = mine(ticket);
        if (ids.empty()) {
            PlayerTasks::say(player, "No tienes ningún vehículo en el depósito.");
            return;
        }
        dialogs_.list(player, "Depósito", describeMine(ids),
                      [this, ids](IPlayer& p, rp::core::SessionTicket t, const DialogReply& reply) {
                          if (reply.item < 0 || static_cast<std::size_t>(reply.item) >= ids.size()) return;
                          if (!vehicles_.all().count(ids[reply.item])) return;
                          choose(p, t, ids[reply.item], {rp::domain::VehicleAction::Tow, vehicles_.towFee()});
                      });
    }

    /// What stands for a place on its GPS card: a car for the dealer, the tow truck, a pump.
    /// Vehicle ids are the game's own; 1686 is the pump pickup model (dev.prineside.com).
    static int modelOfPlace(int kind) {
        switch (static_cast<rp::domain::PlaceKind>(kind)) {
            case rp::domain::PlaceKind::Dealer: return 411;   // Infernus
            case rp::domain::PlaceKind::Depot: return 525;    // Tow Truck
            case rp::domain::PlaceKind::Fuel: return 1686;    // petrolpumpnew
            default: return 1239;
        }
    }

    /// Your vehicles, a card each with its model and name. Choosing one opens its card.
    void showMine(IPlayer& player, rp::core::SessionTicket ticket, std::size_t wantedPage) {
        namespace theme = rp::domain::theme;
        personal_.want(player, "vehicle");
        const auto ids = mine(ticket);
        const auto page = rp::domain::pageOf(ids.size(), kGridSlots, wantedPage);
        std::vector<rp::domain::Item> items;
        for (std::size_t i = page.from; i < page.to; ++i) {
            const auto& data = vehicles_.all().at(ids[i]).data;
            items.push_back({std::to_string(ids[i]), data.name(), data.impounded() ? 1 : 0, false, 0, data.model(), 1.0f,
                             data.colour()});
        }
        personal_.show(player, "vehicle", [&](Panels::Canvas& canvas) {
            itemGrid(
                canvas, {rp::domain::screen::kGrid.x, rp::domain::screen::kGrid.y}, items, -1,
                [](const rp::domain::Item& i) { return i.quantity ? std::string("Depósito") : std::string(); },
                [this, first = page.from, ids](int i) -> Click {
                    return [this, id = ids[first + i]](IPlayer& p, rp::core::SessionTicket t) { showCard(p, t, id); };
                });
            const auto side = rp::domain::screen::kSide;
            canvas.text({side.x, side.y + 4.0f}, "Toca un vehículo", 0.9f, theme::kMuted);
            canvas.text({side.x, side.y + 15.0f}, "para ver su ficha.", 0.9f, theme::kMuted);
            if (page.count > 1) {
                canvas.button({side.x, side.y + 110.0f, side.w, 18.0f},
                              "Más " + std::to_string(page.number + 1) + "/" + std::to_string(page.count),
                              theme::kCard, theme::kGold,
                              [this, next = (page.number + 1) % page.count](IPlayer& p, rp::core::SessionTicket t) {
                                  showMine(p, t, next);
                              });
            }
        });
    }

    void locate(IPlayer& player, int id) {
        const auto it = vehicles_.all().find(id);
        if (it == vehicles_.all().end()) return;
        if (it->second.data.impounded()) {
            PlayerTasks::say(player, "Está en el depósito municipal (búscalo en /gps).");
            return;
        }
        rp::vehicles::VehicleState state;
        if (!vehicles_.stateOf(it->first, state)) return;
        personal_.close(player);
        gps_.guideTo(player, {it->second.data.name(), Vehicles::vectorOf(state.position()), it->second.data.model()});
        PlayerTasks::say(player, "Marcado en el radar: " + it->second.data.name() + ".");
    }

    void trunk(IPlayer& player, rp::core::SessionTicket ticket, int id, bool opening = true) {
        tasks_.run(ticket,
            [this, t = target(player, ticket, id)] { return gateway_.trunk(t); },
            [this, id, opening](IPlayer& p, rp::core::SessionTicket, rp::vehicles::TrunkResponse trunk) {
                if (trunk.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::fail(p, trunk.message() + ".");
                    return;
                }
                if (opening) chat_.act(p, "abre el maletero");
                std::vector<std::pair<std::string, bool>> moves;  // item, into the trunk
                std::vector<std::string> rows;
                int held = 0;
                for (const auto& item : trunk.stored()) {
                    held += item.quantity();
                    moves.emplace_back(item.key(), false);
                    rows.push_back("Sacar: " + item.name() + " x" + std::to_string(item.quantity()));
                }
                for (const auto& item : trunk.carried()) {
                    moves.emplace_back(item.key(), true);
                    rows.push_back("Guardar: " + item.name() + " x" + std::to_string(item.quantity()));
                }
                if (rows.empty()) {
                    PlayerTasks::say(p, "El maletero está vacío y no llevas nada.");
                    return;
                }
                const std::string title =
                    "Maletero " + std::to_string(held) + "/" + std::to_string(trunk.capacity());
                dialogs_.list(p, title, rows,
                              [this, id, moves](IPlayer& chooser, rp::core::SessionTicket t, const DialogReply& reply) {
                                  if (reply.item < 0 || static_cast<std::size_t>(reply.item) >= moves.size()) return;
                                  move(chooser, t, id, moves[reply.item].first, moves[reply.item].second);
                              });
            });
    }

    void move(IPlayer& player, rp::core::SessionTicket ticket, int id, const std::string& item, bool intoTrunk) {
        tasks_.run(ticket,
            [this, t = target(player, ticket, id), item, intoTrunk] { return gateway_.moveTrunk(t, item, intoTrunk); },
            [this, id](IPlayer& p, rp::core::SessionTicket t, rp::vehicles::VehicleResult result) {
                settle(p, result, false);
                if (result.status() == rp::common::STATUS_CODE_OK) trunk(p, t, id, false);  // keep it open
            });
    }

    PlayerTasks& tasks_;
    rp::infrastructure::VehicleGateway& gateway_;
    Vehicles& vehicles_;
    Spots& spots_;
    Dialogs& dialogs_;
    Hud& hud_;
    Gps& gps_;
    RoleplayChat& chat_;
    PersonalWindow& personal_;
    bool signed_ = false;
};

}  // namespace rp::features
