#pragma once

#include <sdk.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "core/session_registry.hpp"
#include "domain/character.hpp"
#include "domain/item.hpp"
#include "domain/layout.hpp"
#include "domain/shop_counter.hpp"
#include "domain/spot.hpp"
#include "domain/theme.hpp"
#include "features/feature.hpp"
#include "infrastructure/inventory_gateway.hpp"

namespace rp::features {

class Crates;
class Dialogs;
class Doors;
class Hand;
class Hud;
class Interaction;
class LyingObjects;
class Neighbour;
class Panels;
class PersonalWindow;
class PlayerTasks;
class Respawn;
class RoleplayChat;
class Spots;
class Weapons;

/// The bag section of the personal window (N key), things lying around and the shops behind some doors (their counters are spots).
class Inventory final : public Feature, public PlayerChangeEventHandler, public PlayerTextEventHandler {
public:
    Inventory(PlayerTasks& tasks, rp::infrastructure::InventoryGateway& inventory, Spots& spots, Dialogs& dialogs,
              Panels& panels, Interaction& interaction, Hud& hud, Doors& doors, Respawn& respawn, RoleplayChat& chat,
              PersonalWindow& personal, Hand& hand, Weapons& weapons, Crates& crates, LyingObjects& lying);
    void attach() override;
    void detach() override;

    /// Loads at startup; later refreshes drop what expired.
    void onTick(TimePoint now) override;
    void onPlayerKeyStateChange(IPlayer& player, uint32_t newKeys, uint32_t oldKeys) override;
    bool onPlayerCommandText(IPlayer& player, StringView message) override;

    /// In the world again: shows what they left in the hand.
    void arrived(rp::core::SessionTicket ticket);

private:
    rp::domain::Credentials credentials(rp::core::SessionTicket ticket);
    std::string characterOf(rp::core::SessionTicket ticket);

    // The shop's window (it replaces the N window while open).
    static constexpr float kLeft = 153.0f, kTop = 110.0f, kWidth = 334.0f;

    void load(rp::core::SessionTicket ticket);

    /// The bag section: a click on a card does what the mode says (use, give or drop) and, only
    /// when there is something, "Aquí" at the foot: what the place or what you are doing offers.
    /// All of it comes from the providers' roles.
    void showBag(IPlayer& player, rp::domain::Bag bag, rp::domain::BagMode mode, std::size_t page);
    void clickCard(IPlayer& player, rp::core::SessionTicket ticket, const rp::domain::Item& item,
                   rp::domain::BagMode mode, std::size_t page);

    /// Shows the bag again with what is left, if it is still what is on screen.
    void refreshBag(IPlayer& player, rp::core::SessionTicket ticket, rp::domain::BagMode mode, std::size_t page);
    void chooseReceiver(IPlayer& player, rp::core::SessionTicket ticket, const rp::domain::Item& item, std::size_t page);
    void use(IPlayer& player, rp::core::SessionTicket ticket, const std::string& key, std::size_t page);
    void give(IPlayer& player, rp::core::SessionTicket ticket, const std::string& key, const Neighbour& other,
              std::size_t page);
    void drop(IPlayer& player, rp::core::SessionTicket ticket, const std::string& key, std::size_t page);
    /// What to run before moving this item: the bullets spent are written down first.
    std::function<void()> before(IPlayer& player, rp::core::SessionTicket ticket, const std::string& key);
    /// That thing on the ground, if it is still there and within reach.
    const rp::domain::GroundItem* within(IPlayer& player, int groundId) const;
    void pickUp(IPlayer& player, rp::core::SessionTicket ticket, int groundId);
    void openShop(rp::core::SessionTicket ticket, int doorId, bool selling = false, int chosen = 0);
    void showShop(IPlayer& player, int doorId, rp::infrastructure::Shop shop, bool selling, int chosen);
    void trade(IPlayer& player, rp::core::SessionTicket ticket, int doorId, const std::string& key, bool buying,
               int chosen);
    /// Tells why not; otherwise what is in the hand now is shown.
    bool refused(IPlayer& player, const rp::infrastructure::ItemResult& result);
    void refreshGround();
    void draw();

    /// One counter for every door to a shop interior, each in its own virtual world.
    void putUpCounters();

    PlayerTasks& tasks_;
    rp::infrastructure::InventoryGateway& inventory_;
    Spots& spots_;
    Dialogs& dialogs_;
    Panels& panels_;
    Interaction& interaction_;
    Hud& hud_;
    Doors& doors_;
    Respawn& respawn_;
    RoleplayChat& chat_;
    PersonalWindow& personal_;
    Hand& hand_;
    Weapons& weapons_;
    Crates& crates_;
    LyingObjects& lying_;
    std::vector<rp::domain::GroundItem> ground_;
    unsigned shopsSeen_ = 0;
    TimePoint nextRefresh_{};
};

}  // namespace rp::features
