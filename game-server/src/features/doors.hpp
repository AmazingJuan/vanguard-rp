#pragma once

#include <sdk.hpp>

#include <Server/Components/Pickups/pickups.hpp>
#include <Server/Components/TextLabels/textlabels.hpp>

#include <chrono>
#include <string>
#include <utility>
#include <vector>

#include "domain/door.hpp"
#include "domain/money_command.hpp"
#include "domain/text_encoding.hpp"
#include "features/dialogs.hpp"
#include "features/feature.hpp"
#include "features/gps.hpp"
#include "features/hud.hpp"
#include "features/interaction.hpp"
#include "features/proximity.hpp"
#include "infrastructure/world_gateway.hpp"

namespace rp::features {

/// Entrances to interiors. F goes through, a tap of Y opens the door menu, holding it lists the rest.
class Doors final : public Feature,
                    public PlayerChangeEventHandler,
                    public PlayerTextEventHandler,
                    public PlayerSpawnEventHandler {
public:
    Doors(PlayerTasks& tasks, rp::infrastructure::WorldGateway& world, IPickupsComponent*& pickups,
          ITextLabelsComponent*& labels, Dialogs& dialogs, Interaction& interaction, Hud& hud, Gps& gps)
        : tasks_(tasks), world_(world), pickups_(pickups), labels_(labels), dialogs_(dialogs),
          interaction_(interaction), hud_(hud), gps_(gps) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerChangeDispatcher().addEventHandler(this);
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
        tasks_.core.getPlayers().getPlayerSpawnDispatcher().addEventHandler(this);
        interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
            const auto hit = rp::domain::doorAt(doors_, spotOf(player));
            if (!hit.door) return;
            const int id = hit.door->id;
            if (hit.inside) {
                options.push_back({"Salir de " + hit.door->name,
                                   [this](IPlayer& p, rp::core::SessionTicket) { leave(p); }});
            }
            options.push_back({"Puerta: " + hit.door->name,
                               [this, id](IPlayer& p, rp::core::SessionTicket t) { openMenu(p, t, id); },
                               rp::domain::Role::Primary, rp::domain::priority::kDoor});
        });
        gps_.add([this](std::vector<Place>& places) {
            for (const auto& door : doors_) {
                places.push_back({door.name, {door.outside.x, door.outside.y, door.outside.z}});
            }
        });
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerChangeDispatcher().removeEventHandler(this);
        tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
        tasks_.core.getPlayers().getPlayerSpawnDispatcher().removeEventHandler(this);
    }

    /// Loads at startup and retries until the backend answers.
    void onTick(TimePoint now) override {
        for (std::size_t i = 0; i < thaws_.size();) {
            if (now < thaws_[i].second) {
                ++i;
                continue;
            }
            if (tasks_.sessions.find(thaws_[i].first)) {
                if (IPlayer* p = tasks_.core.getPlayers().get(thaws_[i].first.playerId)) p->setControllable(true);
            }
            thaws_.erase(thaws_.begin() + i);
        }
        if (loaded_ || now < nextLoad_) return;
        nextLoad_ = now + std::chrono::seconds(40);  // longer than a call can take
        reload();
    }

    void onPlayerKeyStateChange(IPlayer& player, uint32_t newKeys, uint32_t oldKeys) override {
        const bool pressed = (newKeys & Key::SECONDARY_ATTACK) && !(oldKeys & Key::SECONDARY_ATTACK);
        if (!pressed || player.getState() != PlayerState_OnFoot) return;
        const auto ticket = tasks_.inWorld(player.getID());
        const auto hit = rp::domain::doorAt(doors_, spotOf(player));
        if (!ticket || !hit.door || holding(*ticket)) return;
        if (hit.inside) leave(player);  // nobody gets locked in
        else use(*ticket, hit.door->id, rp::domain::DoorAction::Enter);
    }

    bool onPlayerCommandText(IPlayer& player, StringView message) override {
        if (std::string_view(message.data(), message.size()) != "/puerta") return false;
        if (tasks_.inWorld(player.getID())) askName(player);
        return true;
    }

    static rp::domain::Spot spotOf(IPlayer& p) {
        const Vector3 at = p.getPosition();
        return {at.x, at.y, at.z, p.getRotation().ToEuler().z, static_cast<int>(p.getInterior()),
                p.getVirtualWorld()};
    }

    /// The shop someone is standing in, if any.
    const rp::domain::Door* shopAround(IPlayer& player) const {
        const int world = player.getVirtualWorld();
        for (const auto& door : doors_) {
            if (door.shop && door.inside.virtualWorld == world &&
                static_cast<int>(player.getInterior()) == door.inside.interior) {
                return &door;
            }
        }
        return nullptr;
    }

    /// Logging back in inside a door that no longer exists.
    void onPlayerSpawn(IPlayer& player) override {
        if (player.getInterior()) hold(player);
        rescue(player, {});
    }

private:
    static constexpr int kArrow = 1318;
    static constexpr int kForSale = 1273;
    static constexpr int kFirstDoorWorld = 1000;

    const rp::domain::Door* find(int id) const {
        for (const auto& door : doors_) {
            if (door.id == id) return &door;
        }
        return nullptr;
    }

    rp::domain::Credentials credentials(rp::core::SessionTicket ticket) {
        const auto* s = tasks_.sessions.find(ticket);
        return {s->accountId(), s->sessionToken()};
    }

    std::string characterOf(rp::core::SessionTicket ticket) {
        return tasks_.sessions.find(ticket)->characterId();
    }

    bool holding(rp::core::SessionTicket ticket) const {
        for (const auto& [held, until] : thaws_) {
            if (held.playerId == ticket.playerId && held.generation == ticket.generation) return true;
        }
        return false;
    }

    /// Holds someone still while the client loads the floor under their feet.
    void hold(IPlayer& player) {
        if (const auto ticket = tasks_.inWorld(player.getID())) {
            player.setControllable(false);
            thaws_.emplace_back(*ticket, Time::now() + std::chrono::milliseconds(1500));
        }
    }

    void teleport(IPlayer& player, const rp::domain::Spot& to) {
        tasks_.watch(player.getID()).expectMove(Time::now());
        player.setInterior(to.interior);
        player.setVirtualWorld(to.virtualWorld);
        player.setPosition({to.x, to.y, to.z});
        player.setCameraBehind();
        hold(player);
    }

    void leave(IPlayer& player) {
        const auto hit = rp::domain::doorAt(doors_, spotOf(player));
        if (hit.door && hit.inside) teleport(player, hit.door->outside);
    }

    /// Takes out whoever stands in the world of a door that is gone.
    void rescue(IPlayer& player, const std::vector<rp::domain::Door>& before) {
        const int world = player.getVirtualWorld();
        if (!loaded_ || world < kFirstDoorWorld) return;
        for (const auto& door : doors_) {
            if (door.inside.virtualWorld == world) return;
        }
        rp::domain::Spot out{1481.0f, -1749.0f, 13.5f, 0.0f, 0, 0};  // the town hall
        for (const auto& door : before) {
            if (door.inside.virtualWorld == world) out = door.outside;
        }
        teleport(player, out);
    }

    void reload() {
        tasks_.io.dispatch([this] { return world_.listDoors(); },
                           [this](rp::infrastructure::DoorList list) {
                               const auto before = std::move(doors_);
                               doors_ = std::move(list.doors);
                               interiors_ = std::move(list.interiors);
                               loaded_ = true;
                               draw();
                               for (IPlayer* p : tasks_.core.getPlayers().players()) rescue(*p, before);
                           });
    }

    /// Recreates the pickups and floating texts; there are few and they change rarely.
    void draw() {
        for (int id : pickupIds_) {
            if (pickups_) pickups_->release(id);
        }
        for (int id : labelIds_) {
            if (labels_) labels_->release(id);
        }
        pickupIds_.clear();
        labelIds_.clear();
        for (const auto& door : doors_) {
            mark(door.outside, door.price > 0 ? kForSale : kArrow, rp::domain::doorSign(door));
            mark(door.inside, kArrow, std::string(rp::domain::theme::kTagMuted) + "[F] Salir");
        }
    }

    void mark(const rp::domain::Spot& at, int model, const std::string& sign) {
        if (pickups_) {
            // Type 1 shows the model and nothing happens on touching it. Not "static":
            // open.mp never releases static pickups.
            if (IPickup* p = pickups_->create(model, 1, {at.x, at.y, at.z}, at.virtualWorld, false)) {
                pickupIds_.push_back(p->getID());
            }
        }
        if (labels_) {
            const auto text = rp::domain::utf8ToClient(sign);
            if (ITextLabel* l = labels_->create(StringView(text.data(), text.size()), Colour::White(),
                                                {at.x, at.y, at.z + 0.6f}, 12.0f, at.virtualWorld, true)) {
                labelIds_.push_back(l->getID());
            }
        }
    }

    void openMenu(IPlayer&, rp::core::SessionTicket ticket, int doorId) {
        tasks_.run(ticket,
            [this, who = credentials(ticket), character = characterOf(ticket), doorId] {
                return world_.describeDoor(who, character, doorId);
            },
            [this, doorId](IPlayer& p, rp::core::SessionTicket, rp::infrastructure::DoorMenu menu) {
                if (!menu.message.empty()) {
                    PlayerTasks::fail(p, menu.message + ".");
                    return;
                }
                if (menu.options.empty()) {
                    PlayerTasks::fail(p, "Está cerrada con llave y no es tuya.");
                    return;
                }
                std::vector<std::string> rows;
                for (const auto& o : menu.options) rows.push_back(rp::domain::doorActionLabel(o));
                dialogs_.list(p, menu.title, rows,
                              [this, doorId, options = menu.options](IPlayer& chooser, rp::core::SessionTicket t,
                                                                     const DialogReply& reply) {
                                  if (reply.item < 0 || static_cast<std::size_t>(reply.item) >= options.size()) return;
                                  choose(chooser, t, doorId, options[reply.item]);
                              });
            });
    }

    /// Asks for whatever else the chosen action needs.
    void choose(IPlayer& player, rp::core::SessionTicket ticket, int doorId,
                const rp::domain::DoorOption& option) {
        using rp::domain::DoorAction;
        if (!standingAt(player, doorId)) return;
        switch (option.action) {
            case DoorAction::Buy:
            case DoorAction::Sell:
            case DoorAction::ChangeLocks:
            case DoorAction::Delete:
                dialogs_.confirm(player, "Confirmar", "¿" + rp::domain::doorActionLabel(option) + "?",
                                 [this, doorId, option](IPlayer&, rp::core::SessionTicket t, const DialogReply&) {
                                     use(t, doorId, option.action, {}, option.amount);
                                 });
                break;
            case DoorAction::SetPrice:
                dialogs_.input(player, "Precio", "Precio de venta (0 para retirarla):",
                               [this, doorId](IPlayer& p, rp::core::SessionTicket t, const DialogReply& reply) {
                                   const auto price = reply.text == "0" ? std::optional<long long>(0)
                                                                        : rp::domain::parseAmount(reply.text);
                                   if (!price) PlayerTasks::fail(p, "Escribe una cantidad en números.");
                                   else use(t, doorId, DoorAction::SetPrice, {}, *price);
                               });
                break;
            case DoorAction::GiveKey: {
                const auto people = neighbours(tasks_, player);
                if (people.empty()) {
                    PlayerTasks::fail(player, "No hay nadie a tu lado.");
                    return;
                }
                std::vector<std::string> rows;
                for (const auto& n : people) rows.push_back(n.name);
                dialogs_.list(player, "Dar una llave a", rows,
                              [this, doorId, people](IPlayer& p, rp::core::SessionTicket t, const DialogReply& reply) {
                                  if (reply.item < 0 || static_cast<std::size_t>(reply.item) >= people.size()) return;
                                  const auto& other = people[reply.item];
                                  if (!tasks_.sessions.find(other.ticket)) {
                                      PlayerTasks::say(p, other.name + " ya se desconectó.");
                                      return;
                                  }
                                  use(t, doorId, DoorAction::GiveKey, characterOf(other.ticket));
                              });
                break;
            }
            default:
                use(ticket, doorId, option.action);
        }
    }

    bool standingAt(IPlayer& player, int doorId) {
        const auto hit = rp::domain::doorAt(doors_, spotOf(player));
        if (hit.door && hit.door->id == doorId) return true;
        PlayerTasks::fail(player, "Te alejaste de la puerta.");
        return false;
    }

    void use(rp::core::SessionTicket ticket, int doorId, rp::domain::DoorAction action,
             const std::string& targetId = {}, long long amount = 0) {
        tasks_.run(ticket,
            [this, who = credentials(ticket), character = characterOf(ticket), doorId, action, targetId, amount] {
                return world_.useDoor(who, character, doorId, action, targetId, amount);
            },
            [this, doorId, action](IPlayer& p, rp::core::SessionTicket, rp::infrastructure::DoorResult result) {
                if (!result.ok) {
                    PlayerTasks::fail(p, result.message + ".");
                    return;
                }
                if (!result.message.empty()) hud_.notice(p, result.message);
                p.resetMoney();
                p.giveMoney(static_cast<int>(result.cash));
                if (action == rp::domain::DoorAction::Enter) {
                    const auto hit = rp::domain::doorAt(doors_, spotOf(p));
                    if (hit.door && hit.door->id == doorId) teleport(p, hit.door->inside);
                }
                if (result.changed) reload();
            });
    }

    /// Staff: a new door where they stand.
    void askName(IPlayer& player) {
        dialogs_.input(player, "Puerta nueva", "Nombre del lugar:",
                       [this](IPlayer& p, rp::core::SessionTicket, const DialogReply& reply) {
                           if (interiors_.empty()) {
                               PlayerTasks::say(p, "Todavía no se cargaron los interiores.");
                               return;
                           }
                           dialogs_.list(p, "¿A qué interior lleva?", interiors_,
                                         [this, name = reply.text](IPlayer& chooser, rp::core::SessionTicket t,
                                                                   const DialogReply& pick) {
                                             create(chooser, t, name, pick.item);
                                         });
                       });
    }

    void create(IPlayer& player, rp::core::SessionTicket ticket, const std::string& name, int item) {
        if (item < 0 || static_cast<std::size_t>(item) >= interiors_.size()) return;
        tasks_.run(ticket,
            [this, who = credentials(ticket), character = characterOf(ticket), name,
             interior = interiors_[item], at = spotOf(player)] {
                return world_.createDoor(who, character, name, interior, at);
            },
            [this](IPlayer& p, rp::core::SessionTicket, rp::infrastructure::DoorResult result) {
                PlayerTasks::fail(p, result.message + ".");
                if (result.changed) reload();
            });
    }

    PlayerTasks& tasks_;
    rp::infrastructure::WorldGateway& world_;
    IPickupsComponent*& pickups_;
    ITextLabelsComponent*& labels_;
    Dialogs& dialogs_;
    Interaction& interaction_;
    Hud& hud_;
    Gps& gps_;
    std::vector<rp::domain::Door> doors_;
    std::vector<std::string> interiors_;
    std::vector<int> pickupIds_;
    std::vector<int> labelIds_;
    std::vector<std::pair<rp::core::SessionTicket, TimePoint>> thaws_;
    bool loaded_ = false;
    TimePoint nextLoad_{};
};

}  // namespace rp::features
