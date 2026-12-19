#pragma once

#include <sdk.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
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

class Dialogs;
class Doors;
class Hud;
class Interaction;
class Neighbour;
class Panels;
class PersonalWindow;
class PlayerTasks;
class Respawn;
class RoleplayChat;
class Spots;

/// The bag section of the personal window (N key), things lying around and the shops behind some doors (their counters are spots).
class Inventory final : public Feature, public PlayerChangeEventHandler, public PlayerTextEventHandler {
public:
    Inventory(PlayerTasks& tasks, rp::infrastructure::InventoryGateway& inventory, Spots& spots, Dialogs& dialogs,
              Panels& panels, Interaction& interaction, Hud& hud, Doors& doors, Respawn& respawn, RoleplayChat& chat,
              PersonalWindow& personal);
    void attach() override;
    void detach() override;

    /// Loads at startup; later refreshes drop what expired.
    void onTick(TimePoint now) override;
    void onPlayerKeyStateChange(IPlayer& player, uint32_t newKeys, uint32_t oldKeys) override;
    bool onPlayerCommandText(IPlayer& player, StringView message) override;
private:
    rp::domain::Credentials credentials(rp::core::SessionTicket ticket);
    std::string characterOf(rp::core::SessionTicket ticket);

    // The shop's window (it replaces the N window while open).
    static constexpr float kLeft = 153.0f, kTop = 110.0f, kWidth = 334.0f;

    void load(rp::core::SessionTicket ticket);

    /// The bag section: the bag as a grid (picking a card shows what can be done with it) with
    /// the chosen one at its right and, only when there is something, "Aquí" at the foot: what
    /// the place or what you are doing offers. All of it comes from the providers' roles.
    void showBag(IPlayer& player, std::vector<rp::domain::Item> items, int chosen);

    /// Shows the bag again with what is left, if it is still what is on screen.
    void refreshBag(IPlayer& player, rp::core::SessionTicket ticket);
    void chooseReceiver(IPlayer& player, const rp::domain::Item& item);
    void use(rp::core::SessionTicket ticket, const std::string& key);
    void give(IPlayer& player, rp::core::SessionTicket ticket, const std::string& key, const Neighbour& other);
    void drop(IPlayer& player, rp::core::SessionTicket ticket, const std::string& key);
    void pickUp(IPlayer& player, rp::core::SessionTicket ticket, int groundId);
    void openShop(rp::core::SessionTicket ticket, int doorId, bool selling = false, int chosen = 0);
    void showShop(IPlayer& player, int doorId, rp::infrastructure::Shop shop, bool selling, int chosen);
    void trade(IPlayer& player, rp::core::SessionTicket ticket, int doorId, const std::string& key, bool buying,
               int chosen);
    static bool refused(IPlayer& player, const rp::infrastructure::ItemResult& result);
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
    std::vector<rp::domain::GroundItem> ground_;
    unsigned shopsSeen_ = 0;
    TimePoint nextRefresh_{};
};

}  // namespace rp::features
