#include "features/doors.hpp"

#include "domain/interaction_rank.hpp"
#include "domain/theme.hpp"
#include "features/dialogs.hpp"
#include "features/gps.hpp"
#include "features/hud.hpp"
#include "features/interaction.hpp"
#include "features/player_tasks.hpp"
#include "features/proximity.hpp"
#include "features/spots.hpp"
#include "infrastructure/world_gateway.hpp"

namespace rp::features {

Doors::Doors(PlayerTasks& tasks, rp::infrastructure::WorldGateway& world, Spots& spots, Dialogs& dialogs,
             Interaction& interaction, Hud& hud, Gps& gps)
    : tasks_(tasks), world_(world), spots_(spots), dialogs_(dialogs), interaction_(interaction), hud_(hud),
      gps_(gps) {}

void Doors::attach() {
    tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
    tasks_.core.getPlayers().getPlayerSpawnDispatcher().addEventHandler(this);
    interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
        const auto hit = rp::domain::doorAt(doors_, spotOf(player));
        if (!hit.door) return;
        const int id = hit.door->id;
        const rp::domain::Spot& side = hit.inside ? hit.door->inside : hit.door->outside;
        const Vector3 here = player.getPosition();
        const float dx = here.x - side.x, dy = here.y - side.y, dz = here.z - side.z;
        options.push_back({(hit.inside ? "Salir de " : "Entrar a ") + hit.door->name,
                           [this](IPlayer& p, rp::core::SessionTicket) { pass(p); },
                           rp::domain::Role::Primary, rp::domain::priority::kDoor,
                           std::sqrt(dx * dx + dy * dy + dz * dz)});
        options.push_back({rp::domain::theme::fit("Esta puerta: " + hit.door->name, rp::domain::screen::kHereChars),
                           [this, id](IPlayer& p, rp::core::SessionTicket t) { openMenu(p, t, id); }});
    });
    gps_.add([this](std::vector<Place>& places) {
        for (const auto& door : doors_) {
            places.push_back({door.name, {door.outside.x, door.outside.y, door.outside.z}, kForSale});  // the house icon
        }
    });
}

void Doors::detach() {
    tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
    tasks_.core.getPlayers().getPlayerSpawnDispatcher().removeEventHandler(this);
}

void Doors::onTick(TimePoint now) {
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

bool Doors::onPlayerCommandText(IPlayer& player, StringView message) {
    if (std::string_view(message.data(), message.size()) != "/puerta") return false;
    if (tasks_.inWorld(player.getID())) askName(player);
    return true;
}

rp::domain::Spot Doors::spotOf(IPlayer& p) {
    const Vector3 at = p.getPosition();
    return {at.x, at.y, at.z, p.getRotation().ToEuler().z, static_cast<int>(p.getInterior()),
            p.getVirtualWorld()};
}

const rp::domain::Door* Doors::shopAround(IPlayer& player) const {
    const int world = player.getVirtualWorld();
    for (const auto& door : doors_) {
        if (door.shop && door.inside.virtualWorld == world &&
            static_cast<int>(player.getInterior()) == door.inside.interior) {
            return &door;
        }
    }
    return nullptr;
}

void Doors::onPlayerSpawn(IPlayer& player) {
    if (player.getInterior()) hold(player);
    rescue(player, {});
}

void Doors::pass(IPlayer& player) {
    if (player.getState() != PlayerState_OnFoot) return;
    const auto ticket = tasks_.inWorld(player.getID());
    const auto hit = rp::domain::doorAt(doors_, spotOf(player));
    if (!ticket || !hit.door || holding(*ticket)) return;
    if (hit.inside) leave(player);  // nobody gets locked in
    else use(*ticket, hit.door->id, rp::domain::DoorAction::Enter);
}

const rp::domain::Door* Doors::find(int id) const {
    for (const auto& door : doors_) {
        if (door.id == id) return &door;
    }
    return nullptr;
}

rp::domain::Credentials Doors::credentials(rp::core::SessionTicket ticket) {
    const auto* s = tasks_.sessions.find(ticket);
    return {s->accountId(), s->sessionToken()};
}

std::string Doors::characterOf(rp::core::SessionTicket ticket) {
    return tasks_.sessions.find(ticket)->characterId();
}

bool Doors::holding(rp::core::SessionTicket ticket) const {
    for (const auto& [held, until] : thaws_) {
        if (held.playerId == ticket.playerId && held.generation == ticket.generation) return true;
    }
    return false;
}

void Doors::hold(IPlayer& player) {
    if (const auto ticket = tasks_.inWorld(player.getID())) {
        player.setControllable(false);
        thaws_.emplace_back(*ticket, Time::now() + std::chrono::milliseconds(1500));
    }
}

void Doors::teleport(IPlayer& player, const rp::domain::Spot& to) {
    tasks_.watch(player.getID()).expectMove(Time::now());
    player.setInterior(to.interior);
    player.setVirtualWorld(to.virtualWorld);
    player.setPosition({to.x, to.y, to.z});
    player.setCameraBehind();
    hold(player);
}

void Doors::leave(IPlayer& player) {
    const auto hit = rp::domain::doorAt(doors_, spotOf(player));
    if (hit.door && hit.inside) teleport(player, hit.door->outside);
}

void Doors::rescue(IPlayer& player, const std::vector<rp::domain::Door>& before) {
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

void Doors::reload() {
    tasks_.io.dispatch([this] { return world_.listDoors(); },
                       [this](rp::infrastructure::DoorList list) {
                           const auto before = std::move(doors_);
                           doors_ = std::move(list.doors);
                           interiors_ = std::move(list.interiors);
                           loaded_ = true;
                           ++version_;
                           draw();
                           for (IPlayer* p : tasks_.core.getPlayers().players()) rescue(*p, before);
                       });
}

void Doors::draw() {
    std::vector<Spots::Def> defs;
    const auto mark = [&](const rp::domain::Spot& at, int model, const std::string& sign) {
        Spots::Def def;
        def.label = sign;
        def.position = {at.x, at.y, at.z};
        def.interior = at.interior;
        def.world = at.virtualWorld;
        def.model = model;
        def.labelRange = 12.0f;
        defs.push_back(std::move(def));
    };
    for (const auto& door : doors_) {
        mark(door.outside, door.price > 0 ? kForSale : kArrow, rp::domain::doorSign(door));
        mark(door.inside, kArrow, std::string(rp::domain::theme::kTagMuted) + "[F] Salir");
    }
    spots_.set("doors", std::move(defs));
}

void Doors::openMenu(IPlayer&, rp::core::SessionTicket ticket, int doorId) {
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

void Doors::choose(IPlayer& player, rp::core::SessionTicket ticket, int doorId,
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

bool Doors::standingAt(IPlayer& player, int doorId) {
    const auto hit = rp::domain::doorAt(doors_, spotOf(player));
    if (hit.door && hit.door->id == doorId) return true;
    PlayerTasks::fail(player, "Te alejaste de la puerta.");
    return false;
}

void Doors::use(rp::core::SessionTicket ticket, int doorId, rp::domain::DoorAction action,
                const std::string& targetId, long long amount) {
    tasks_.run(ticket,
        [this, who = credentials(ticket), character = characterOf(ticket), doorId, action, targetId, amount] {
            return world_.useDoor(who, character, doorId, action, targetId, amount);
        },
        [this, doorId, action](IPlayer& p, rp::core::SessionTicket t, rp::infrastructure::DoorResult result) {
            if (!result.ok) {
                PlayerTasks::fail(p, result.message + ".");
                // A door for sale that will not let you in: its menu is where it can be bought.
                const auto* door = find(doorId);
                if (action == rp::domain::DoorAction::Enter && door && door->price > 0) openMenu(p, t, doorId);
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

void Doors::askName(IPlayer& player) {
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

void Doors::create(IPlayer& player, rp::core::SessionTicket ticket, const std::string& name, int item) {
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

}  // namespace rp::features
