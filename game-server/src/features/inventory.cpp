#include "features/inventory.hpp"

#include <Server/Components/TextDraws/textdraws.hpp>

#include "domain/interaction_rank.hpp"
#include "domain/lying.hpp"
#include "features/crates.hpp"
#include "features/dialogs.hpp"
#include "features/doors.hpp"
#include "features/hand.hpp"
#include "features/hud.hpp"
#include "features/interaction.hpp"
#include "features/item_grid.hpp"
#include "features/lying_objects.hpp"
#include "features/panels.hpp"
#include "features/personal_window.hpp"
#include "features/player_tasks.hpp"
#include "features/progress.hpp"
#include "features/proximity.hpp"
#include "features/respawn.hpp"
#include "features/roleplay_chat.hpp"
#include "features/spots.hpp"
#include "features/weapons.hpp"

namespace rp::features {

Inventory::Inventory(PlayerTasks& tasks, rp::infrastructure::InventoryGateway& inventory, Spots& spots, Dialogs& dialogs,
                     Panels& panels, Interaction& interaction, Hud& hud, Doors& doors, Respawn& respawn, RoleplayChat& chat,
                     PersonalWindow& personal, Hand& hand, Weapons& weapons, Crates& crates, LyingObjects& lying)
    : tasks_(tasks), inventory_(inventory), spots_(spots), dialogs_(dialogs), panels_(panels),
      interaction_(interaction), hud_(hud), doors_(doors), respawn_(respawn), chat_(chat), personal_(personal), hand_(hand), weapons_(weapons), crates_(crates), lying_(lying) {}

void Inventory::attach() {
    weapons_.onFell([this] { refreshGround(); });
    crates_.ground({[this](IPlayer& p, int id) {
                        return within(p, id) != nullptr;
                    },
                    [this](IPlayer& p, rp::core::SessionTicket t, int id) { pickUp(p, t, id); },
                    [this] { refreshGround(); }});
    personal_.add({"bag", "Mochila", 0, {}, [this](IPlayer&, rp::core::SessionTicket t) { load(t); }});
    tasks_.core.getPlayers().getPlayerChangeDispatcher().addEventHandler(this);
    tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
    interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
        if (crates_.carrying(player)) return;  // no arm is free
        if (const auto* item = rp::domain::itemAt(ground_, Doors::spotOf(player))) {
            const auto here = Doors::spotOf(player);
            const float dx = here.x - item->at.x, dy = here.y - item->at.y, dz = here.z - item->at.z;
            const bool crate = item->capacity > 0;
            options.push_back({(crate ? "Abrir " : "Recoger ") + item->name,
                               [this, crate, id = item->id](IPlayer& p, rp::core::SessionTicket t) {
                                   if (crate) crates_.open(p, t, id);
                                   else pickUp(p, t, id);
                               },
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
        [this](IPlayer& p, rp::core::SessionTicket, rp::domain::Bag bag) {
            hand_.hold(p, bag.handModel);
            showBag(p, std::move(bag), rp::domain::BagMode::Use, 0);
        });
}

void Inventory::arrived(rp::core::SessionTicket ticket) {
    if (!tasks_.sessions.find(ticket)) return;
    tasks_.run(ticket,
        [this, who = credentials(ticket), character = characterOf(ticket)] {
            return inventory_.inventory(who, character);
        },
        [this](IPlayer& p, rp::core::SessionTicket, rp::domain::Bag bag) { hand_.hold(p, bag.handModel); });
    weapons_.sync(ticket);
}

void Inventory::showBag(IPlayer& player, rp::domain::Bag bag, rp::domain::BagMode mode, std::size_t wantedPage) {
    namespace theme = rp::domain::theme;
    namespace screen = rp::domain::screen;
    using rp::domain::BagMode;
    weapons_.describe(player, bag);
    std::vector<Option> here;
    if (const auto ticket = tasks_.inWorld(player.getID())) {
        here = interaction_.ofRole(player, *ticket, rp::domain::Role::Secondary);
    }
    if (here.size() > screen::kHereMax) here.resize(screen::kHereMax);
    const auto page = rp::domain::pageOf(bag.items.size(), screen::kBagCards, wantedPage);
    personal_.show(player, "bag", [&](Panels::Canvas& canvas) {
        const auto modeButton = [&](std::size_t slot, const std::string& label, BagMode which) {
            const bool current = which == mode;
            canvas.button(screen::bagMode(slot), current && !canvas.graphic() ? "> " + label : label,
                          current ? theme::kGold : theme::kCard, current ? theme::kPanel : theme::kText,
                          [this, bag, which, at = page.number](IPlayer& p, rp::core::SessionTicket) {
                              showBag(p, bag, which, at);
                          });
        };
        modeButton(0, "Usar", BagMode::Use);
        modeButton(1, "Dar", BagMode::Give);
        modeButton(2, "Soltar", BagMode::Drop);
        if (page.count > 1) {
            canvas.button(screen::kBagPage, "Más " + std::to_string(page.number + 1) + "/" + std::to_string(page.count),
                          theme::kCard, theme::kGold,
                          [this, bag, mode, next = (page.number + 1) % page.count](IPlayer& p, rp::core::SessionTicket) {
                              showBag(p, bag, mode, next);
                          });
        }
        const std::string hint = bag.items.empty() ? "No llevas nada" : rp::domain::bagHint(mode);
        canvas.text({screen::kBagHint.x, screen::kBagHint.y + 3.5f}, hint, 0.9f, theme::kMuted);
        canvas.text({screen::kBagSlots.x + screen::kBagSlots.w, screen::kBagSlots.y + 3.5f},
                    "Huecos " + std::to_string(bag.slotsUsed) + "/" + std::to_string(bag.slots), 0.9f,
                    bag.slotsUsed >= bag.slots ? theme::kDanger : theme::kMuted, TextDrawAlignment_Right);

        const std::size_t shown = page.to - page.from;
        for (std::size_t i = 0; i < screen::kBagCards; ++i) {
            const auto cell = screen::bagCard(i);
            if (i >= shown) {
                canvas.box(cell, theme::kCard);
                continue;
            }
            const auto& item = bag.items[page.from + i];
            const auto corner = rp::domain::bagCaption(item);
            canvas.model(cell, item.model, item.held ? theme::kCardChosen : theme::kCard,
                         corner.empty() ? item.name : item.name + "  " + corner,
                         [this, item, mode, at = page.number](IPlayer& p, rp::core::SessionTicket t) {
                             clickCard(p, t, item, mode, at);
                         });
        }
        for (std::size_t row = 0; row * 5 < shown; ++row) canvas.box(screen::bagNames(row), theme::kPanel);
        for (std::size_t i = 0; i < shown; ++i) {
            const auto cell = screen::bagCard(i);
            const auto& item = bag.items[page.from + i];
            canvas.text({cell.x + cell.w / 2.0f, cell.y + cell.h - 10.5f}, theme::fit(item.name, screen::kBagChars),
                        0.85f, theme::kText, TextDrawAlignment_Center);
            canvas.text({cell.x + cell.w - 4.0f, cell.y + 3.0f}, rp::domain::bagCaption(item), 0.9f, theme::kGold,
                        TextDrawAlignment_Right);
        }
        // The marks of what is in the hand and the weapon out: always two, unseen when not needed, so that the
        // window keeps its shape.
        std::size_t marks = 0;
        for (std::size_t i = 0; i < shown && marks < 2; ++i) {
            if (!bag.items[page.from + i].held) continue;
            const auto cell = screen::bagCard(i);
            canvas.box({cell.x, cell.y, cell.w, 2.0f}, theme::kGold);
            ++marks;
        }
        for (; marks < 2; ++marks) canvas.box({screen::bagCard(0).x, screen::bagCard(0).y, screen::bagCard(0).w, 2.0f}, 0);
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

void Inventory::clickCard(IPlayer& player, rp::core::SessionTicket ticket, const rp::domain::Item& item,
                          rp::domain::BagMode mode, std::size_t page) {
    switch (mode) {
        case rp::domain::BagMode::Use: use(player, ticket, item.key, page); break;
        case rp::domain::BagMode::Give: chooseReceiver(player, ticket, item, page); break;
        case rp::domain::BagMode::Drop: drop(player, ticket, item.key, page); break;
    }
}

void Inventory::refreshBag(IPlayer& player, rp::core::SessionTicket ticket, rp::domain::BagMode mode,
                           std::size_t page) {
    if (!personal_.shows(player, "bag")) return;
    tasks_.run(ticket,
        [this, who = credentials(ticket), character = characterOf(ticket)] {
            return inventory_.inventory(who, character);
        },
        [this, mode, page](IPlayer& p, rp::core::SessionTicket, rp::domain::Bag bag) {
            hand_.hold(p, bag.handModel);
            // They may have closed it, or gone to another tab, while the backend answered.
            if (personal_.shows(p, "bag")) showBag(p, std::move(bag), mode, page);
        });
}

void Inventory::chooseReceiver(IPlayer& player, rp::core::SessionTicket ticket, const rp::domain::Item& item,
                               std::size_t page) {
    const auto people = neighbours(tasks_, player);
    if (people.empty()) {
        PlayerTasks::fail(player, "No hay nadie a tu lado.");
        return;
    }
    if (people.size() == 1) {  // nobody else it could be for
        give(player, ticket, item.key, people.front(), page);
        return;
    }
    std::vector<std::string> rows;
    for (const auto& n : people) rows.push_back(n.name);
    dialogs_.list(player, "Dar " + item.name, rows,
                  [this, people, page, key = item.key](IPlayer& p, rp::core::SessionTicket t, const DialogReply& reply) {
                      if (reply.item < 0 || static_cast<std::size_t>(reply.item) >= people.size()) return;
                      give(p, t, key, people[reply.item], page);
                  });
}

std::function<void()> Inventory::before(IPlayer& player, rp::core::SessionTicket ticket, const std::string& key) {
    if (!rp::domain::touchesWeapons(key)) return [] {};
    return weapons_.saver(player, *tasks_.sessions.find(ticket));
}

void Inventory::use(IPlayer& player, rp::core::SessionTicket ticket, const std::string& key, std::size_t page) {
    const bool weapon = rp::domain::isWeapon(key);
    if (weapon && weapons_.drawn(player) == key) {
        weapons_.putAway(player);
        hud_.notice(player, "Guardaste el arma");
        refreshBag(player, ticket, rp::domain::BagMode::Use, page);
        return;
    }
    if (weapon && player.getState() != PlayerState_OnFoot) {
        PlayerTasks::fail(player, "Bájate para sacar un arma.");
        return;
    }
    tasks_.run(ticket,
        [this, save = before(player, ticket, key), who = credentials(ticket), character = characterOf(ticket), key, health = player.getHealth(),
         armour = player.getArmour()] {
            save();
            return inventory_.use(who, character, key, health, armour);
        },
        [this, page, key, weapon](IPlayer& p, rp::core::SessionTicket t, rp::infrastructure::ItemResult result) {
            if (refused(p, result)) return;
            if (weapon) {
                weapons_.sync(t, [this, page, key, name = result.itemName](IPlayer& q, rp::core::SessionTicket u) {
                    weapons_.arm(q, key);
                    hud_.notice(q, "En la mano: " + name + " (" + rp::domain::serialOf(key) + ")");
                    refreshBag(q, u, rp::domain::BagMode::Use, page);
                });
                return;
            }
            if (result.handModel) weapons_.putAway(p);  // one thing in the hand
            refreshBag(p, t, rp::domain::BagMode::Use, page);
            if (result.heal <= 0 && result.armor <= 0) {
                hud_.notice(p, (result.handModel ? "En la mano: " : "Guardaste: ") + result.itemName);
                return;
            }
            const float health = std::min(100.0f, p.getHealth() + result.heal);
            const float armour = result.armor > 0 ? std::min(100.0f, result.armor) : p.getArmour();
            tasks_.watch(p.getID()).grant({health, armour}, Time::now());
            p.setHealth(health);
            p.setArmour(armour);
            hud_.notice(p, "Usaste: " + result.itemName);
        });
}

void Inventory::give(IPlayer& player, rp::core::SessionTicket ticket, const std::string& key, const Neighbour& other,
                     std::size_t page) {
    IPlayer* them = tasks_.sessions.find(other.ticket) ? tasks_.core.getPlayers().get(other.ticket.playerId)
                                                       : nullptr;
    if (!them || !nextTo(player, *them)) {
        PlayerTasks::say(player, other.name + " ya no está a tu lado.");
        return;
    }
    tasks_.run(ticket,
        [this, save = before(player, ticket, key), who = credentials(ticket), character = characterOf(ticket), key,
         target = characterOf(other.ticket)] {
            save();
            return inventory_.give(who, character, key, target);
        },
        [this, other, page, key](IPlayer& p, rp::core::SessionTicket t, rp::infrastructure::ItemResult result) {
            if (refused(p, result)) return;
            if (rp::domain::touchesWeapons(key)) {
                weapons_.sync(t);
                weapons_.sync(other.ticket);
            }
            if (rp::domain::isCrate(key)) arrived(other.ticket);  // it is in their arms now
            refreshBag(p, t, rp::domain::BagMode::Give, page);
            hud_.notice(p, "Diste: " + result.itemName);
            if (IPlayer* receiver = tasks_.core.getPlayers().get(other.ticket.playerId);
                receiver && tasks_.sessions.find(other.ticket)) {
                hud_.notice(*receiver, "Recibiste: " + result.itemName);
            }
        });
}

void Inventory::drop(IPlayer& player, rp::core::SessionTicket ticket, const std::string& key, std::size_t page) {
    if (player.getState() != PlayerState_OnFoot) {
        PlayerTasks::fail(player, "Bájate para soltar cosas.");
        return;
    }
    const auto here = Doors::spotOf(player);
    const bool crate = rp::domain::isCrate(key);
    const auto at = crate ? rp::domain::inFront(here) : rp::domain::atFeet(here);
    if (crate && crates_.blocksDoor(at)) {
        PlayerTasks::fail(player, "Aquí no: taparías la puerta.");
        return;
    }
    tasks_.run(ticket,
        [this, save = before(player, ticket, key), who = credentials(ticket), character = characterOf(ticket), key, at] {
            save();
            return inventory_.drop(who, character, key, at);
        },
        [this, page, key](IPlayer& p, rp::core::SessionTicket t, rp::infrastructure::ItemResult result) {
            if (refused(p, result)) return;
            if (rp::domain::touchesWeapons(key)) weapons_.sync(t);
            refreshBag(p, t, rp::domain::BagMode::Drop, page);
            chat_.act(p, "deja algo en el suelo");
            hud_.notice(p, "Soltaste: " + result.itemName);
            refreshGround();
        });
}

const rp::domain::GroundItem* Inventory::within(IPlayer& player, int groundId) const {
    for (const auto& item : ground_) {
        if (item.id == groundId) return rp::domain::itemAt({item}, Doors::spotOf(player)) ? &item : nullptr;
    }
    return nullptr;
}

void Inventory::pickUp(IPlayer& player, rp::core::SessionTicket ticket, int groundId) {
    const auto* item = within(player, groundId);
    if (!item) {
        PlayerTasks::fail(player, "Ya no está a tu alcance.");
        return;
    }
    tasks_.run(ticket,
        [this, who = credentials(ticket), character = characterOf(ticket), groundId] {
            return inventory_.pickUp(who, character, groundId);
        },
        [this, key = item->key](IPlayer& p, rp::core::SessionTicket t, rp::infrastructure::ItemResult result) {
            if (!refused(p, result)) {
                if (rp::domain::touchesWeapons(key)) weapons_.sync(t);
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
    if (result.ok) hand_.hold(player, result.handModel);
    else PlayerTasks::fail(player, result.message + ".");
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
        def.label = item.capacity > 0
            ? rp::domain::spotText(item.name + "  " + std::to_string(item.count) + "/" + std::to_string(item.capacity), "[F] Abrir caja")
            : rp::domain::spotText(item.name, "[F] Recoger");
        def.position = {item.at.x, item.at.y, item.at.z};
        def.world = item.at.virtualWorld;
        def.model = rp::domain::liesStill(item) ? 0 : item.model;
        def.labelRange = 6.0f;
        defs.push_back(std::move(def));
    }
    spots_.set("ground", std::move(defs));
    lying_.set(ground_);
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
