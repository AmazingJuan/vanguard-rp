#pragma once

#include <sdk.hpp>

#include <Server/Components/Pickups/pickups.hpp>
#include <Server/Components/TextLabels/textlabels.hpp>

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

#include "domain/item.hpp"
#include "domain/text_encoding.hpp"
#include "features/dialogs.hpp"
#include "features/doors.hpp"
#include "features/feature.hpp"
#include "features/hud.hpp"
#include "features/interaction.hpp"
#include "features/proximity.hpp"
#include "infrastructure/inventory_gateway.hpp"

namespace rp::features {

/// Pockets (N key), things lying around and the shops behind some doors.
class Inventory final : public Feature, public PlayerChangeEventHandler, public PlayerTextEventHandler {
public:
    Inventory(PlayerTasks& tasks, rp::infrastructure::InventoryGateway& inventory, IPickupsComponent*& pickups,
              ITextLabelsComponent*& labels, Dialogs& dialogs, Interaction& interaction, Hud& hud, Doors& doors)
        : tasks_(tasks), inventory_(inventory), pickups_(pickups), labels_(labels), dialogs_(dialogs),
          interaction_(interaction), hud_(hud), doors_(doors) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerChangeDispatcher().addEventHandler(this);
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
        interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
            if (const auto* item = rp::domain::itemAt(ground_, Doors::spotOf(player))) {
                options.push_back({"Recoger " + item->name,
                                   [this, id = item->id](IPlayer& p, rp::core::SessionTicket t) { pickUp(p, t, id); }});
            }
            if (const auto* door = doors_.shopAround(player)) {
                options.push_back({"Tienda: " + door->name, [this, id = door->id](IPlayer&, rp::core::SessionTicket t) {
                                       openShop(t, id);
                                   }});
            }
            options.push_back({"Mochila", [this](IPlayer&, rp::core::SessionTicket t) { open(t); }});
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

    void open(rp::core::SessionTicket ticket) {
        tasks_.run(ticket,
            [this, who = credentials(ticket), character = characterOf(ticket)] {
                return inventory_.inventory(who, character);
            },
            [this](IPlayer& p, rp::core::SessionTicket, std::vector<rp::domain::Item> items) {
                if (items.empty()) {
                    dialogs_.message(p, "Mochila", "No llevas nada.\nEn las tiendas puedes comprar comida y más.");
                    return;
                }
                std::vector<std::string> rows;
                for (const auto& i : items) rows.push_back(i.name + " x" + std::to_string(i.quantity));
                dialogs_.list(p, "Mochila", rows,
                              [this, items](IPlayer& chooser, rp::core::SessionTicket, const DialogReply& reply) {
                                  if (reply.item < 0 || static_cast<std::size_t>(reply.item) >= items.size()) return;
                                  actions(chooser, items[reply.item]);
                              });
            });
    }

    void actions(IPlayer& player, const rp::domain::Item& item) {
        std::vector<std::string> rows;
        if (item.usable) rows.push_back("Usar");
        rows.push_back("Dar a alguien");
        rows.push_back("Tirar uno al suelo");
        dialogs_.list(player, item.name, rows,
                      [this, item, rows](IPlayer& p, rp::core::SessionTicket t, const DialogReply& reply) {
                          if (reply.item < 0 || static_cast<std::size_t>(reply.item) >= rows.size()) return;
                          if (rows[reply.item] == "Usar") use(t, item.key);
                          else if (rows[reply.item] == "Dar a alguien") chooseReceiver(p, item);
                          else drop(p, t, item.key);
                      });
    }

    void chooseReceiver(IPlayer& player, const rp::domain::Item& item) {
        const auto people = neighbours(tasks_, player);
        if (people.empty()) {
            PlayerTasks::say(player, "No hay nadie a tu lado.");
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
            [this](IPlayer& p, rp::core::SessionTicket, rp::infrastructure::ItemResult result) {
                if (refused(p, result)) return;
                if (result.heal > 0) p.setHealth(std::min(100.0f, p.getHealth() + result.heal));
                if (result.armor > 0) p.setArmour(std::min(100.0f, result.armor));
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
            [this](IPlayer& p, rp::core::SessionTicket, rp::infrastructure::ItemResult result) {
                if (refused(p, result)) return;
                hud_.notice(p, "Tiraste: " + result.itemName);
                refreshGround();
            });
    }

    void pickUp(IPlayer& player, rp::core::SessionTicket ticket, int groundId) {
        const auto* item = rp::domain::itemAt(ground_, Doors::spotOf(player));
        if (!item || item->id != groundId) {
            PlayerTasks::say(player, "Ya no está a tu alcance.");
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

    void openShop(rp::core::SessionTicket ticket, int doorId) {
        tasks_.run(ticket,
            [this, who = credentials(ticket), character = characterOf(ticket), doorId] {
                return inventory_.shop(who, character, doorId);
            },
            [this, doorId](IPlayer& p, rp::core::SessionTicket, rp::infrastructure::Shop shop) {
                if (!shop.message.empty()) {
                    PlayerTasks::say(p, shop.message + ".");
                    return;
                }
                std::vector<std::string> rows;
                for (const auto& i : shop.forSale) rows.push_back("Comprar " + i.name + " - $" + std::to_string(i.price));
                for (const auto& i : shop.wanted) {
                    rows.push_back("Vender " + i.name + " (tienes " + std::to_string(i.quantity) + ") - $" +
                                   std::to_string(i.price));
                }
                dialogs_.list(p, "Tienda", rows,
                              [this, doorId, shop](IPlayer& buyer, rp::core::SessionTicket t, const DialogReply& reply) {
                                  if (reply.item < 0) return;
                                  const auto row = static_cast<std::size_t>(reply.item);
                                  const bool buying = row < shop.forSale.size();
                                  if (!buying && row - shop.forSale.size() >= shop.wanted.size()) return;
                                  const auto& item = buying ? shop.forSale[row] : shop.wanted[row - shop.forSale.size()];
                                  trade(buyer, t, doorId, item.key, buying);
                              });
            });
    }

    void trade(IPlayer& player, rp::core::SessionTicket ticket, int doorId, const std::string& key, bool buying) {
        const auto* door = doors_.shopAround(player);
        if (!door || door->id != doorId) {
            PlayerTasks::say(player, "Ya no estás en la tienda.");
            return;
        }
        tasks_.run(ticket,
            [this, buying, who = credentials(ticket), character = characterOf(ticket), doorId, key] {
                return inventory_.trade(buying, who, character, doorId, key);
            },
            [this, buying, doorId](IPlayer& p, rp::core::SessionTicket t, rp::infrastructure::ItemResult result) {
                if (refused(p, result)) return;
                p.resetMoney();
                p.giveMoney(static_cast<int>(result.cash));
                hud_.notice(p, (buying ? "Compraste: " : "Vendiste: ") + result.itemName);
                openShop(t, doorId);  // keep shopping
            });
    }

    static bool refused(IPlayer& player, const rp::infrastructure::ItemResult& result) {
        if (!result.ok) PlayerTasks::say(player, result.message + ".");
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
                const auto text = rp::domain::utf8ToClient(item.name + "\n[Y] Recoger");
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
    Interaction& interaction_;
    Hud& hud_;
    Doors& doors_;
    std::vector<rp::domain::GroundItem> ground_;
    std::vector<int> pickupIds_;
    std::vector<int> labelIds_;
    TimePoint nextRefresh_{};
};

}  // namespace rp::features
