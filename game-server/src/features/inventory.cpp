#include "features/inventory.hpp"

#include <Server/Components/TextDraws/textdraws.hpp>

#include "domain/interaction_rank.hpp"
#include "features/dialogs.hpp"
#include "features/doors.hpp"
#include "features/hud.hpp"
#include "features/interaction.hpp"
#include "features/item_grid.hpp"
#include "features/panels.hpp"
#include "features/personal_window.hpp"
#include "features/player_tasks.hpp"
#include "features/progress.hpp"
#include "features/proximity.hpp"
#include "features/respawn.hpp"
#include "features/roleplay_chat.hpp"
#include "features/spots.hpp"

namespace rp::features {

Inventory::Inventory(PlayerTasks& tasks, rp::infrastructure::InventoryGateway& inventory, Spots& spots, Dialogs& dialogs,
                     Panels& panels, Interaction& interaction, Hud& hud, Doors& doors, Respawn& respawn, RoleplayChat& chat,
                     PersonalWindow& personal)
    : tasks_(tasks), inventory_(inventory), spots_(spots), dialogs_(dialogs), panels_(panels),
      interaction_(interaction), hud_(hud), doors_(doors), respawn_(respawn), chat_(chat), personal_(personal) {}

void Inventory::attach() {
    personal_.add({"bag", "Mochila", 0, {}, [this](IPlayer&, rp::core::SessionTicket t) { load(t); }});
    tasks_.core.getPlayers().getPlayerChangeDispatcher().addEventHandler(this);
    tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
    interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
        if (const auto* item = rp::domain::itemAt(ground_, Doors::spotOf(player))) {
            const auto here = Doors::spotOf(player);
            const float dx = here.x - item->at.x, dy = here.y - item->at.y, dz = here.z - item->at.z;
            options.push_back({"Recoger " + item->name,
                               [this, id = item->id](IPlayer& p, rp::core::SessionTicket t) { pickUp(p, t, id); },
                               rp::domain::Role::Primary, rp::domain::priority::kGround,
                               std::sqrt(dx * dx + dy * dy + dz * dz)});
        }
    });
}

void Inventory::detach() {
    tasks_.core.getPlayers().getPlayerChangeDispatcher().removeEventHandler(this);
    tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
}

void Inventory::onTick(TimePoint now) {
    if (shopsSeen_ != doors_.version()) putUpCounters();
    if (now < nextRefresh_) return;
    nextRefresh_ = now + std::chrono::seconds(60);
    refreshGround();
}

void Inventory::onPlayerKeyStateChange(IPlayer& player, uint32_t newKeys, uint32_t oldKeys) {
    const bool pressed = (newKeys & Key::NO) && !(oldKeys & Key::NO);
    if (!pressed || (player.getState() != PlayerState_OnFoot && player.getState() != PlayerState_Driver)) return;
    // On foot beside a vehicle, or at its wheel, N opens its card; anywhere else, the bag.
    if (const auto ticket = tasks_.inWorld(player.getID())) {
        personal_.go(player, *ticket, personal_.landingFor(player, *ticket));
    }
}

bool Inventory::onPlayerCommandText(IPlayer& player, StringView message) {
    if (std::string_view(message.data(), message.size()) != "/inv") return false;
    if (const auto ticket = tasks_.inWorld(player.getID())) personal_.go(player, *ticket, "bag");
    return true;
}

rp::domain::Credentials Inventory::credentials(rp::core::SessionTicket ticket) {
    const auto* s = tasks_.sessions.find(ticket);
    return {s->accountId(), s->sessionToken()};
}

std::string Inventory::characterOf(rp::core::SessionTicket ticket) {
    return tasks_.sessions.find(ticket)->characterId();
}

void Inventory::load(rp::core::SessionTicket ticket) {
    tasks_.run(ticket,
        [this, who = credentials(ticket), character = characterOf(ticket)] {
            return inventory_.inventory(who, character);
        },
        [this](IPlayer& p, rp::core::SessionTicket, std::vector<rp::domain::Item> items) {
            showBag(p, std::move(items), 0);
        });
}

void Inventory::showBag(IPlayer& player, std::vector<rp::domain::Item> items, int chosen) {
    namespace theme = rp::domain::theme;
    namespace screen = rp::domain::screen;
    if (chosen >= static_cast<int>(items.size())) chosen = 0;
    std::vector<Option> here;
    if (const auto ticket = tasks_.inWorld(player.getID())) {
        here = interaction_.ofRole(player, *ticket, rp::domain::Role::Secondary);
    }
    if (here.size() > screen::kHereMax) here.resize(screen::kHereMax);
    const rp::domain::Rect side = screen::kSide;
    personal_.show(player, "bag", [&](Panels::Canvas& canvas) {
        itemGrid(
            canvas, {screen::kGrid.x, screen::kGrid.y}, items, chosen,
            [](const rp::domain::Item& i) { return "x" + std::to_string(i.quantity); },
            [this, items](int i) -> Click {
                return [this, items, i](IPlayer& p, rp::core::SessionTicket) { showBag(p, items, i); };
            });
        if (items.empty()) {
            canvas.text({side.x, side.y + 4.0f}, "No llevas nada.", 1.0f, theme::kMuted);
            canvas.text({side.x, side.y + 16.0f}, "En las tiendas hay", 0.9f, theme::kMuted);
            canvas.text({side.x, side.y + 26.0f}, "comida y más.", 0.9f, theme::kMuted);
        } else {
            const rp::domain::Item item = items[chosen];
            canvas.heading({side.x, side.y + 4.0f}, theme::fit(item.name, 16), 1.0f, theme::kText);
            float y = side.y + 24.0f;
            if (item.usable) {
                canvas.button({side.x, y, side.w, 20.0f}, "USAR", theme::kGold, theme::kPanel,
                              [this, key = item.key](IPlayer&, rp::core::SessionTicket t) { use(t, key); });
            }
            y += 26.0f;
            canvas.button({side.x, y, side.w, 20.0f}, "DAR", theme::kCardChosen, theme::kText,
                          [this, item](IPlayer& p, rp::core::SessionTicket) { chooseReceiver(p, item); });
            y += 26.0f;
            canvas.button({side.x, y, side.w, 20.0f}, "TIRAR", theme::kCard, theme::kDanger,
                          [this, key = item.key](IPlayer& p, rp::core::SessionTicket t) { drop(p, t, key); });
        }
        if (here.empty()) return;
        canvas.text({screen::kPersonal.x + 8.0f, screen::kPersonal.y + screen::kHereLabelY}, "AQUÍ", 0.9f,
                    theme::kGold);
        for (std::size_t i = 0; i < here.size(); ++i) {
            // What it does starts after the window is gone: it may open another one.
            canvas.button(screen::hereButton(i), here[i].label, theme::kCardChosen, theme::kText,
                          [this, run = here[i].run](IPlayer& p, rp::core::SessionTicket t) {
                              personal_.close(p);
                              run(p, t);
                          });
        }
    });
}

void Inventory::refreshBag(IPlayer& player, rp::core::SessionTicket ticket) {
    if (personal_.shows(player, "bag")) load(ticket);
}

void Inventory::chooseReceiver(IPlayer& player, const rp::domain::Item& item) {
    const auto people = neighbours(tasks_, player);
    if (people.empty()) {
        PlayerTasks::fail(player, "No hay nadie a tu lado.");
        return;
    }
    std::vector<std::string> rows;
    for (const auto& n : people) rows.push_back(n.name);
    dialogs_.list(player, "Dar " + item.name, rows,
                  [this, people, key = item.key](IPlayer& p, rp::core::SessionTicket t, const DialogReply& reply) {
                      if (reply.item < 0 || static_cast<std::size_t>(reply.item) >= people.size()) return;
                      give(p, t, key, people[reply.item]);
                  });
}

void Inventory::use(rp::core::SessionTicket ticket, const std::string& key) {
    tasks_.run(ticket,
        [this, who = credentials(ticket), character = characterOf(ticket), key] {
            return inventory_.use(who, character, key);
        },
        [this](IPlayer& p, rp::core::SessionTicket t, rp::infrastructure::ItemResult result) {
            if (refused(p, result)) return;
            refreshBag(p, t);
            if (result.heal > 0 || result.armor > 0) {
                const float health = std::min(100.0f, p.getHealth() + result.heal);
                const float armour = result.armor > 0 ? std::min(100.0f, result.armor) : p.getArmour();
                tasks_.watch(p.getID()).grant({health, armour}, Time::now());
                p.setHealth(health);
                p.setArmour(armour);
            }
            hud_.notice(p, "Usaste: " + result.itemName);
        });
}

void Inventory::give(IPlayer& player, rp::core::SessionTicket ticket, const std::string& key, const Neighbour& other) {
    IPlayer* them = tasks_.sessions.find(other.ticket) ? tasks_.core.getPlayers().get(other.ticket.playerId)
                                                       : nullptr;
    if (!them || !nextTo(player, *them)) {
        PlayerTasks::say(player, other.name + " ya no está a tu lado.");
        return;
    }
    tasks_.run(ticket,
        [this, who = credentials(ticket), character = characterOf(ticket), key,
         target = characterOf(other.ticket)] { return inventory_.give(who, character, key, target); },
        [this, other](IPlayer& p, rp::core::SessionTicket, rp::infrastructure::ItemResult result) {
            if (refused(p, result)) return;
            hud_.notice(p, "Diste: " + result.itemName);
            if (IPlayer* receiver = tasks_.core.getPlayers().get(other.ticket.playerId);
                receiver && tasks_.sessions.find(other.ticket)) {
                hud_.notice(*receiver, "Recibiste: " + result.itemName);
            }
        });
}

void Inventory::drop(IPlayer& player, rp::core::SessionTicket ticket, const std::string& key) {
    if (player.getState() != PlayerState_OnFoot) return;
    auto at = Doors::spotOf(player);
    at.z -= 0.6f;  // the position is the waist; things lie near the feet
    tasks_.run(ticket,
        [this, who = credentials(ticket), character = characterOf(ticket), key, at] {
            return inventory_.drop(who, character, key, at);
        },
        [this](IPlayer& p, rp::core::SessionTicket t, rp::infrastructure::ItemResult result) {
            if (refused(p, result)) return;
            refreshBag(p, t);
            chat_.act(p, "deja algo en el suelo");
            hud_.notice(p, "Tiraste: " + result.itemName);
            refreshGround();
        });
}

void Inventory::pickUp(IPlayer& player, rp::core::SessionTicket ticket, int groundId) {
    const auto* item = rp::domain::itemAt(ground_, Doors::spotOf(player));
    if (!item || item->id != groundId) {
        PlayerTasks::fail(player, "Ya no está a tu alcance.");
        return;
    }
    tasks_.run(ticket,
        [this, who = credentials(ticket), character = characterOf(ticket), groundId] {
            return inventory_.pickUp(who, character, groundId);
        },
        [this](IPlayer& p, rp::core::SessionTicket, rp::infrastructure::ItemResult result) {
            if (!refused(p, result)) {
                chat_.act(p, "recoge algo del suelo");
                hud_.notice(p, "Recogiste: " + result.itemName);
            }
            refreshGround();
        });
}

void Inventory::openShop(rp::core::SessionTicket ticket, int doorId, bool selling, int chosen) {
    tasks_.run(ticket,
        [this, who = credentials(ticket), character = characterOf(ticket), doorId] {
            return inventory_.shop(who, character, doorId);
        },
        [this, doorId, selling, chosen](IPlayer& p, rp::core::SessionTicket, rp::infrastructure::Shop shop) {
            if (!shop.message.empty()) {
                PlayerTasks::fail(p, shop.message + ".");
                return;
            }
            showShop(p, doorId, std::move(shop), selling, chosen);
        });
}

void Inventory::showShop(IPlayer& player, int doorId, rp::infrastructure::Shop shop, bool selling, int chosen) {
    namespace theme = rp::domain::theme;
    const auto& all = selling ? shop.wanted : shop.forSale;
    if (chosen >= static_cast<int>(all.size())) chosen = 0;
    // Only one page of cards fits; the chosen one says which.
    const auto page = rp::domain::pageOf(all.size(), kGridSlots, static_cast<std::size_t>(chosen) / kGridSlots);
    const std::vector<rp::domain::Item> items(all.begin() + page.from, all.begin() + page.to);
    const int first = static_cast<int>(page.from);
    panels_.show(player, [&](Panels::Canvas& canvas) {
        canvas.window({kLeft, kTop, kWidth, 236.0f}, shop.food < 0 ? std::string("TIENDA") : "TIENDA - comida: " + std::to_string(shop.food),
                      [this](IPlayer& p, rp::core::SessionTicket) { panels_.close(p); });
        const auto tab = [&](float x, const std::string& label, bool sells) {
            const bool current = sells == selling;
            canvas.button({x, kTop + 24.0f, 162.0f, 16.0f}, label, current ? theme::kCardChosen : theme::kCard,
                          current ? theme::kGold : theme::kMuted,
                          [this, doorId, shop, sells](IPlayer& p, rp::core::SessionTicket) {
                              showShop(p, doorId, shop, sells, 0);
                          });
        };
        tab(kLeft + 4.0f, "COMPRAR", false);
        tab(kLeft + 168.0f, "VENDER", true);
        itemGrid(
            canvas, {kLeft + 6.0f, kTop + 46.0f}, items, chosen - first,
            [](const rp::domain::Item& i) {
                return i.price ? "$" + std::to_string(i.price) : std::string("TUYO");
            },
            [this, doorId, shop, selling, first](int i) -> Click {
                return [this, doorId, shop, selling, at = first + i](IPlayer& p, rp::core::SessionTicket) {
                    showShop(p, doorId, shop, selling, at);
                };
            });
        if (page.count > 1) {
            const int next = static_cast<int>(((page.number + 1) % page.count) * kGridSlots);
            canvas.button({kLeft + 244.0f, kTop + 182.0f, 84.0f, 14.0f},
                          "Mas " + std::to_string(page.number + 1) + "/" + std::to_string(page.count),
                          theme::kCard, theme::kGold,
                          [this, doorId, shop, selling, next](IPlayer& p, rp::core::SessionTicket) {
                              showShop(p, doorId, shop, selling, next);
                          });
        }
        const float bar = kTop + 182.0f;
        if (items.empty()) {
            canvas.text({kLeft + kWidth / 2.0f, bar + 14.0f}, "No llevas nada que compren aqui.", 1.1f,
                        theme::kMuted, TextDrawAlignment_Center);
            return;
        }
        const rp::domain::Item item = items[chosen - first];
        canvas.heading({kLeft + 8.0f, bar + 8.0f}, item.name, 1.4f, theme::kText);
        if (selling) {
            canvas.text({kLeft + 8.0f, bar + 24.0f}, "Tienes " + std::to_string(item.quantity), 1.0f,
                        theme::kMuted);
        }
        canvas.button({kLeft + 208.0f, bar + 20.0f, 120.0f, 24.0f},
                      selling ? "VENDER  $" + std::to_string(item.price)
                              : item.price ? "COMPRAR  $" + std::to_string(item.price) : std::string("PONERME"), theme::kGold,
                      theme::kPanel,
                      [this, doorId, key = item.key, selling, chosen](IPlayer& p, rp::core::SessionTicket t) {
                          trade(p, t, doorId, key, !selling, chosen);
                      });
    });
}

void Inventory::trade(IPlayer& player, rp::core::SessionTicket ticket, int doorId, const std::string& key, bool buying,
                      int chosen) {
    const auto* door = doors_.shopAround(player);
    if (!door || door->id != doorId) {
        panels_.close(player);
        PlayerTasks::fail(player, "Ya no estás en la tienda.");
        return;
    }
    // The panel can stay open while walking off: buying is done at the counter.
    const auto* counter = rp::domain::counterOf(door->inside.interior);
    const Vector3 here = player.getPosition();
    const float dx = here.x - (counter ? counter->x : 0.0f), dy = here.y - (counter ? counter->y : 0.0f),
                dz = here.z - (counter ? counter->z : 0.0f);
    if (!counter || dx * dx + dy * dy + dz * dz > rp::domain::kShopTradeReach * rp::domain::kShopTradeReach) {
        panels_.close(player);
        PlayerTasks::fail(player, "Acércate al mostrador.");
        return;
    }
    tasks_.run(ticket,
        [this, buying, who = credentials(ticket), character = characterOf(ticket), doorId, key] {
            return inventory_.trade(buying, who, character, doorId, key);
        },
        [this, buying, doorId, chosen](IPlayer& p, rp::core::SessionTicket t,
                                       rp::infrastructure::ItemResult result) {
            if (refused(p, result)) return;
            showCash(p, result.cash);
            if (result.skin) respawn_.dress(p, result.skin);
            hud_.notice(p, (result.skin ? "Te pusiste: " : buying ? "Compraste: " : "Vendiste: ") + result.itemName);
            announce(p, result.progress);
            if (panels_.isOpen(p)) openShop(t, doorId, !buying, chosen);  // keep shopping
        });
}

bool Inventory::refused(IPlayer& player, const rp::infrastructure::ItemResult& result) {
    if (!result.ok) PlayerTasks::fail(player, result.message + ".");
    return !result.ok;
}

void Inventory::refreshGround() {
    tasks_.io.dispatch([this] { return inventory_.ground(); },
                       [this](std::vector<rp::domain::GroundItem> items) {
                           ground_ = std::move(items);
                           draw();
                       });
}

void Inventory::draw() {
    std::vector<Spots::Def> defs;
    for (const auto& item : ground_) {
        Spots::Def def;
        def.label = rp::domain::spotText(item.name, "[F] Recoger");
        def.position = {item.at.x, item.at.y, item.at.z};
        def.world = item.at.virtualWorld;
        def.model = item.model;
        def.labelRange = 6.0f;
        defs.push_back(std::move(def));
    }
    spots_.set("ground", std::move(defs));
}

void Inventory::putUpCounters() {
    shopsSeen_ = doors_.version();
    std::vector<Spots::Def> defs;
    for (const auto& door : doors_.all()) {
        const auto* counter = door.shop ? rp::domain::counterOf(door.inside.interior) : nullptr;
        if (!counter) continue;
        Spots::Def def;
        def.label = rp::domain::spotText(counter->title, "[F] Comprar o vender");
        def.position = {counter->x, counter->y, counter->z};
        def.interior = door.inside.interior;
        def.world = door.inside.virtualWorld;
        def.labelRange = 8.0f;
                    def.action = "Comprar o vender";
        def.use = [this, id = door.id](IPlayer&, rp::core::SessionTicket t) { openShop(t, id); };
        defs.push_back(std::move(def));
    }
    spots_.set("shops", std::move(defs));
}

}  // namespace rp::features
