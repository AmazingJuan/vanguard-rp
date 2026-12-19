#pragma once

#include <sdk.hpp>

#include <Server/Components/Pickups/pickups.hpp>
#include <Server/Components/TextLabels/textlabels.hpp>

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

#include "domain/item.hpp"
#include "domain/layout.hpp"
#include "domain/text_encoding.hpp"
#include "domain/theme.hpp"
#include "features/dialogs.hpp"
#include "features/doors.hpp"
#include "features/feature.hpp"
#include "features/hud.hpp"
#include "features/interaction.hpp"
#include "features/item_grid.hpp"
#include "features/panels.hpp"
#include "features/progress.hpp"
#include "features/proximity.hpp"
#include "features/respawn.hpp"
#include "infrastructure/inventory_gateway.hpp"

namespace rp::features {

/// Pockets (N key), things lying around and the shops behind some doors.
class Inventory final : public Feature, public PlayerChangeEventHandler, public PlayerTextEventHandler {
public:
    Inventory(PlayerTasks& tasks, rp::infrastructure::InventoryGateway& inventory, IPickupsComponent*& pickups,
              ITextLabelsComponent*& labels, Dialogs& dialogs, Panels& panels, Interaction& interaction, Hud& hud,
              Doors& doors, Respawn& respawn)
        : tasks_(tasks), inventory_(inventory), pickups_(pickups), labels_(labels), dialogs_(dialogs),
          panels_(panels), interaction_(interaction), hud_(hud), doors_(doors),
          respawn_(respawn) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerChangeDispatcher().addEventHandler(this);
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
        interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
            if (const auto* item = rp::domain::itemAt(ground_, Doors::spotOf(player))) {
                options.push_back({"Recoger " + item->name,
                                   [this, id = item->id](IPlayer& p, rp::core::SessionTicket t) { pickUp(p, t, id); },
                                   rp::domain::Role::Primary, rp::domain::priority::kGround});
            }
            if (const auto* door = doors_.shopAround(player)) {
                options.push_back({"Tienda: " + door->name, [this, id = door->id](IPlayer&, rp::core::SessionTicket t) {
                                       openShop(t, id);
                                   }, rp::domain::Role::Primary, rp::domain::priority::kShop});
            }
            options.push_back({"Mochila", [this](IPlayer&, rp::core::SessionTicket t) { open(t); }, rp::domain::Role::General});
        });
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerChangeDispatcher().removeEventHandler(this);
        tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
    }

    /// Loads at startup; later refreshes drop what expired.
    void onTick(TimePoint now) override {
        if (now < nextRefresh_) return;
        nextRefresh_ = now + std::chrono::seconds(60);
        refreshGround();
    }

    void onPlayerKeyStateChange(IPlayer& player, uint32_t newKeys, uint32_t oldKeys) override {
        const bool pressed = (newKeys & Key::NO) && !(oldKeys & Key::NO);
        if (!pressed || player.getState() != PlayerState_OnFoot) return;
        if (const auto ticket = tasks_.inWorld(player.getID())) open(*ticket);
    }

    bool onPlayerCommandText(IPlayer& player, StringView message) override {
        if (std::string_view(message.data(), message.size()) != "/inv") return false;
        if (const auto ticket = tasks_.inWorld(player.getID())) open(*ticket);
        return true;
    }

private:
    rp::domain::Credentials credentials(rp::core::SessionTicket ticket) {
        const auto* s = tasks_.sessions.find(ticket);
        return {s->accountId(), s->sessionToken()};
    }

    std::string characterOf(rp::core::SessionTicket ticket) {
        return tasks_.sessions.find(ticket)->characterId();
    }

    static constexpr float kLeft = 153.0f, kTop = 110.0f, kWidth = 334.0f;

    void open(rp::core::SessionTicket ticket) {
        tasks_.run(ticket,
            [this, who = credentials(ticket), character = characterOf(ticket)] {
                return inventory_.inventory(who, character);
            },
            [this](IPlayer& p, rp::core::SessionTicket, std::vector<rp::domain::Item> items) {
                showBag(p, std::move(items), 0);
            });
    }

    /// The bag as a grid; picking a card shows what can be done with it.
    void showBag(IPlayer& player, std::vector<rp::domain::Item> items, int chosen) {
        namespace theme = rp::domain::theme;
        if (chosen >= static_cast<int>(items.size())) chosen = 0;
        panels_.show(player, [&](Panels::Canvas& canvas) {
            canvas.window({kLeft, kTop, kWidth, 214.0f}, "MOCHILA",
                          [this](IPlayer& p, rp::core::SessionTicket) { panels_.close(p); });
            itemGrid(
                canvas, {kLeft + 6.0f, kTop + 26.0f}, items, chosen,
                [](const rp::domain::Item& i) { return "x" + std::to_string(i.quantity); },
                [this, items](int i) -> Click {
                    return [this, items, i](IPlayer& p, rp::core::SessionTicket) { showBag(p, items, i); };
                });
            const float bar = kTop + 162.0f;
            if (items.empty()) {
                canvas.text({kLeft + kWidth / 2.0f, bar + 14.0f},
                            "No llevas nada. En las tiendas hay comida y mas.", 1.1f, theme::kMuted,
                            TextDrawAlignment_Center);
                return;
            }
            const rp::domain::Item item = items[chosen];
            canvas.heading({kLeft + 8.0f, bar + 3.0f}, item.name, 1.4f, theme::kText);
            const float y = bar + 24.0f;
            if (item.usable) {
                canvas.button({kLeft + 6.0f, y, 100.0f, 20.0f}, "USAR", theme::kGold, theme::kPanel,
                              [this, key = item.key](IPlayer&, rp::core::SessionTicket t) { use(t, key); });
            }
            canvas.button({kLeft + 117.0f, y, 100.0f, 20.0f}, "DAR", theme::kCardChosen, theme::kText,
                          [this, item](IPlayer& p, rp::core::SessionTicket) { chooseReceiver(p, item); });
            canvas.button({kLeft + 228.0f, y, 100.0f, 20.0f}, "TIRAR", theme::kCard, theme::kDanger,
                          [this, key = item.key](IPlayer& p, rp::core::SessionTicket t) { drop(p, t, key); });
        });
    }

    /// Shows the bag again with what is left, if it is still open.
    void refreshBag(IPlayer& player, rp::core::SessionTicket ticket) {
        if (panels_.isOpen(player)) open(ticket);
    }

    void chooseReceiver(IPlayer& player, const rp::domain::Item& item) {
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

    void use(rp::core::SessionTicket ticket, const std::string& key) {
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

    void give(IPlayer& player, rp::core::SessionTicket ticket, const std::string& key, const Neighbour& other) {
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

    void drop(IPlayer& player, rp::core::SessionTicket ticket, const std::string& key) {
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
                hud_.notice(p, "Tiraste: " + result.itemName);
                refreshGround();
            });
    }

    void pickUp(IPlayer& player, rp::core::SessionTicket ticket, int groundId) {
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
                if (!refused(p, result)) hud_.notice(p, "Recogiste: " + result.itemName);
                refreshGround();
            });
    }

    void openShop(rp::core::SessionTicket ticket, int doorId, bool selling = false, int chosen = 0) {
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

    void showShop(IPlayer& player, int doorId, rp::infrastructure::Shop shop, bool selling, int chosen) {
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

    void trade(IPlayer& player, rp::core::SessionTicket ticket, int doorId, const std::string& key, bool buying,
               int chosen) {
        const auto* door = doors_.shopAround(player);
        if (!door || door->id != doorId) {
            panels_.close(player);
            PlayerTasks::fail(player, "Ya no estás en la tienda.");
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

    static bool refused(IPlayer& player, const rp::infrastructure::ItemResult& result) {
        if (!result.ok) PlayerTasks::fail(player, result.message + ".");
        return !result.ok;
    }

    void refreshGround() {
        tasks_.io.dispatch([this] { return inventory_.ground(); },
                           [this](std::vector<rp::domain::GroundItem> items) {
                               ground_ = std::move(items);
                               draw();
                           });
    }

    void draw() {
        for (int id : pickupIds_) {
            if (pickups_) pickups_->release(id);
        }
        for (int id : labelIds_) {
            if (labels_) labels_->release(id);
        }
        pickupIds_.clear();
        labelIds_.clear();
        for (const auto& item : ground_) {
            const Vector3 at{item.at.x, item.at.y, item.at.z};
            if (pickups_) {
                if (IPickup* p = pickups_->create(item.model, 1, at, item.at.virtualWorld, false)) {
                    pickupIds_.push_back(p->getID());
                }
            }
            if (labels_) {
                const auto text = rp::domain::utf8ToClient(std::string(rp::domain::theme::kTagGold) + item.name + "\n" +
                                                           std::string(rp::domain::theme::kTagMuted) + "[Y] Recoger");
                if (ITextLabel* l = labels_->create(StringView(text.data(), text.size()), Colour::White(), at, 6.0f,
                                                    item.at.virtualWorld, true)) {
                    labelIds_.push_back(l->getID());
                }
            }
        }
    }

    PlayerTasks& tasks_;
    rp::infrastructure::InventoryGateway& inventory_;
    IPickupsComponent*& pickups_;
    ITextLabelsComponent*& labels_;
    Dialogs& dialogs_;
    Panels& panels_;
    Interaction& interaction_;
    Hud& hud_;
    Doors& doors_;
    Respawn& respawn_;
    std::vector<rp::domain::GroundItem> ground_;
    std::vector<int> pickupIds_;
    std::vector<int> labelIds_;
    TimePoint nextRefresh_{};
};

}  // namespace rp::features
