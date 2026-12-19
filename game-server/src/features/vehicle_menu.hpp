#pragma once

#include <sdk.hpp>

#include <Server/Components/Pickups/pickups.hpp>
#include <Server/Components/TextLabels/textlabels.hpp>

#include <string>
#include <vector>

#include "domain/text_encoding.hpp"
#include "features/dialogs.hpp"
#include "features/gps.hpp"
#include "features/hud.hpp"
#include "features/interaction.hpp"
#include "features/progress.hpp"
#include "features/proximity.hpp"
#include "features/vehicles.hpp"

namespace rp::features {

/// The Y options of vehicles: next to one, at the dealer and at the depot.
class VehicleMenu final : public Feature {
public:
    VehicleMenu(PlayerTasks& tasks, rp::infrastructure::VehicleGateway& gateway, Vehicles& vehicles,
                IPickupsComponent*& pickups, ITextLabelsComponent*& labels, Dialogs& dialogs,
                Interaction& interaction, Hud& hud, Gps& gps)
        : tasks_(tasks), gateway_(gateway), vehicles_(vehicles), pickups_(pickups), labels_(labels),
          dialogs_(dialogs), interaction_(interaction), hud_(hud), gps_(gps) {}

    void attach() override {
        interaction_.add([this](IPlayer& player, rp::core::SessionTicket ticket, std::vector<Option>& options) {
            if (const int id = vehicles_.nearest(player)) {
                options.push_back({"Vehículo: " + vehicles_.all().at(id).data.name(),
                                   [this, id](IPlayer& p, rp::core::SessionTicket t) { open(p, t, id); },
                                   rp::domain::Role::Primary, rp::domain::priority::kVehicle});
            }
            if (at(player, rp::domain::PlaceKind::Dealer)) {
                options.push_back({"Comprar un vehículo",
                                   [this](IPlayer& p, rp::core::SessionTicket) { showroom(p); },
                                   rp::domain::Role::Primary, rp::domain::priority::kVehicle});
            }
            if (mine(ticket).empty()) return;
            if (at(player, rp::domain::PlaceKind::Depot)) {
                options.push_back({"Grúa: recuperar un vehículo",
                                   [this](IPlayer& p, rp::core::SessionTicket t) { depot(p, t); },
                                   rp::domain::Role::Primary, rp::domain::priority::kVehicle});
            }
            options.push_back({"Mis vehículos",
                               [this](IPlayer& p, rp::core::SessionTicket t) { locate(p, t); }, rp::domain::Role::General});
        });
        gps_.add([this](std::vector<Place>& places) {
            for (const auto& place : vehicles_.places()) {
                places.push_back({place.name(), Vehicles::vectorOf(place.position())});
            }
        });
    }

    /// The signs go up once the backend has said where the places are.
    void onTick(TimePoint) override {
        if (signed_ || !pickups_ || !labels_ || vehicles_.places().empty()) return;
        signed_ = true;
        for (const auto& place : vehicles_.places()) {
            const Vector3 position = Vehicles::vectorOf(place.position());
            pickups_->create(1239, 1, position, 0, false);
            const bool onFoot = place.kind() == rp::vehicles::PLACE_KIND_DEALER ||
                                place.kind() == rp::vehicles::PLACE_KIND_DEPOT;
            const auto text = rp::domain::utf8ToClient("{F2B134}" + place.name() + "\n{97A2B6}" +
                                                       (onFoot ? "[Y] Ver opciones" : "[Y] junto a tu vehículo"));
            labels_->create(StringView(text.data(), text.size()), Colour::White(),
                            {position.x, position.y, position.z + 0.6f}, 20.0f, 0, true);
        }
    }

private:
    bool at(IPlayer& player, rp::domain::PlaceKind kind) const {
        if (player.getInterior() || player.getVirtualWorld()) return false;
        for (const auto& place : vehicles_.places()) {
            if (static_cast<int>(place.kind()) == static_cast<int>(kind) &&
                within(player.getPosition(), Vehicles::vectorOf(place.position()), 10.0f)) {
                return true;
            }
        }
        return false;
    }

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

    void open(IPlayer& player, rp::core::SessionTicket ticket, int id) {
        tasks_.run(ticket,
            [this, t = target(player, ticket, id)] { return gateway_.describe(t); },
            [this, id](IPlayer& p, rp::core::SessionTicket, rp::vehicles::DescribeVehicleResponse menu) {
                if (menu.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::fail(p, menu.message() + ".");
                    return;
                }
                if (menu.options().empty()) {
                    PlayerTasks::fail(p, "Está cerrado con llave y no es tuyo.");
                    return;
                }
                std::vector<rp::domain::VehicleOption> options;
                std::vector<std::string> rows;
                for (const auto& o : menu.options()) {
                    options.push_back({static_cast<rp::domain::VehicleAction>(o.action()), o.amount()});
                    rows.push_back(rp::domain::vehicleActionLabel(options.back()));
                }
                dialogs_.list(p, menu.title(), rows,
                              [this, id, options](IPlayer& chooser, rp::core::SessionTicket t,
                                                  const DialogReply& reply) {
                                  if (reply.item < 0 || static_cast<std::size_t>(reply.item) >= options.size()) return;
                                  choose(chooser, t, id, options[reply.item]);
                              });
            });
    }

    /// Asks for whatever else the chosen action needs.
    void choose(IPlayer& player, rp::core::SessionTicket ticket, int id, const rp::domain::VehicleOption& option) {
        using rp::domain::VehicleAction;
        switch (option.action) {
            case VehicleAction::Trunk:
                trunk(player, ticket, id);
                break;
            case VehicleAction::Refuel:
            case VehicleAction::Repair:
            case VehicleAction::ChangeLocks:
            case VehicleAction::Sell:
            case VehicleAction::Tow:
                dialogs_.confirm(player, "Confirmar", "¿" + rp::domain::vehicleActionLabel(option) + "?",
                                 [this, id, option](IPlayer& p, rp::core::SessionTicket t, const DialogReply&) {
                                     use(p, t, id, option);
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
                dialogs_.list(player, "Dar una llave a", rows,
                              [this, id, option, people](IPlayer& p, rp::core::SessionTicket t,
                                                         const DialogReply& reply) {
                                  if (reply.item < 0 || static_cast<std::size_t>(reply.item) >= people.size()) return;
                                  const auto* other = tasks_.sessions.find(people[reply.item].ticket);
                                  if (!other) {
                                      PlayerTasks::say(p, people[reply.item].name + " ya se desconectó.");
                                      return;
                                  }
                                  use(p, t, id, option, other->characterId());
                              });
                break;
            }
            default:
                use(player, ticket, id, option);
        }
    }

    void use(IPlayer& player, rp::core::SessionTicket ticket, int id, const rp::domain::VehicleOption& option,
             const std::string& targetId = {}) {
        using rp::domain::VehicleAction;
        // Nobody sells or tows a car with people in it.
        if ((option.action == VehicleAction::Sell || option.action == VehicleAction::Tow) && vehicles_.occupied(id)) {
            PlayerTasks::fail(player, "Hay alguien dentro.");
            return;
        }
        const bool moves = option.action == VehicleAction::Repair || option.action == VehicleAction::Tow;
        tasks_.run(ticket,
            [this, t = target(player, ticket, id), option, targetId] {
                return gateway_.use(t, option.action, targetId, option.amount);
            },
            [this, moves](IPlayer& p, rp::core::SessionTicket, rp::vehicles::VehicleResult result) {
                settle(p, result, moves);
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

    void depot(IPlayer& player, rp::core::SessionTicket ticket) {
        const auto ids = mine(ticket);
        dialogs_.list(player, "Depósito", describeMine(ids),
                      [this, ids](IPlayer& p, rp::core::SessionTicket t, const DialogReply& reply) {
                          if (reply.item < 0 || static_cast<std::size_t>(reply.item) >= ids.size()) return;
                          if (!vehicles_.all().count(ids[reply.item])) return;
                          choose(p, t, ids[reply.item], {rp::domain::VehicleAction::Tow, vehicles_.towFee()});
                      });
    }

    void locate(IPlayer& player, rp::core::SessionTicket ticket) {
        const auto ids = mine(ticket);
        dialogs_.list(player, "Mis vehículos", describeMine(ids),
                      [this, ids](IPlayer& p, rp::core::SessionTicket, const DialogReply& reply) {
                          if (reply.item < 0 || static_cast<std::size_t>(reply.item) >= ids.size()) return;
                          const auto it = vehicles_.all().find(ids[reply.item]);
                          if (it == vehicles_.all().end()) return;
                          if (it->second.data.impounded()) {
                              PlayerTasks::say(p, "Está en el depósito municipal (búscalo en /gps).");
                              return;
                          }
                          rp::vehicles::VehicleState state;
                          if (!vehicles_.stateOf(it->first, state)) return;
                          gps_.guideTo(p, {it->second.data.name(), Vehicles::vectorOf(state.position())});
                      });
    }

    void trunk(IPlayer& player, rp::core::SessionTicket ticket, int id) {
        tasks_.run(ticket,
            [this, t = target(player, ticket, id)] { return gateway_.trunk(t); },
            [this, id](IPlayer& p, rp::core::SessionTicket, rp::vehicles::TrunkResponse trunk) {
                if (trunk.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::fail(p, trunk.message() + ".");
                    return;
                }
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
                if (result.status() == rp::common::STATUS_CODE_OK) trunk(p, t, id);  // keep it open
            });
    }

    PlayerTasks& tasks_;
    rp::infrastructure::VehicleGateway& gateway_;
    Vehicles& vehicles_;
    IPickupsComponent*& pickups_;
    ITextLabelsComponent*& labels_;
    Dialogs& dialogs_;
    Interaction& interaction_;
    Hud& hud_;
    Gps& gps_;
    bool signed_ = false;
};

}  // namespace rp::features
