#pragma once

#include <sdk.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "core/session_registry.hpp"
#include "domain/item.hpp"
#include "domain/layout.hpp"
#include "domain/spot.hpp"
#include "domain/theme.hpp"
#include "domain/vehicle.hpp"
#include "features/feature.hpp"
#include "features/panels.hpp"
#include "infrastructure/vehicle_gateway.hpp"
#include "vehicles/vehicles.pb.h"

namespace rp::features {

class Dialogs;
class Gps;
class Hand;
class Weapons;
class Hud;
class PersonalWindow;
class PlayerTasks;
class RoleplayChat;
class Spots;
class Vehicles;

/// Vehicles: their card (a section of the N window), and the dealer and the tow depot (and the pumps and
/// workshops) as places on the map.
class VehicleMenu final : public Feature {
public:
    VehicleMenu(PlayerTasks& tasks, rp::infrastructure::VehicleGateway& gateway, Vehicles& vehicles, Spots& spots,
                Dialogs& dialogs, Hud& hud, Gps& gps, RoleplayChat& chat, PersonalWindow& personal, Hand& hand,
                Weapons& weapons);
    void attach() override;

    /// The places go up once the backend has said where they are.
    void onTick(TimePoint) override;
private:
    std::vector<int> mine(rp::core::SessionTicket ticket);
    rp::infrastructure::VehicleTarget target(IPlayer& player, rp::core::SessionTicket ticket, int id);

    /// The vehicle whose card the N key shows: the one at whose wheel the person is, or the nearest on foot.
    int vehicleAt(IPlayer& player);
    static const rp::vehicles::VehicleOption* optionOf(const rp::vehicles::DescribeVehicleResponse& menu,
                                                       rp::domain::VehicleAction action);

    /// Asks the backend what can be done and paints the card.
    void showCard(IPlayer& player, rp::core::SessionTicket ticket, int id);

    /// Shows the window again with the card, if the person still wants it; used after what changes it.
    void refreshCard(IPlayer& player, rp::core::SessionTicket ticket, int id, bool reopen);
    static void fact(Panels::Canvas& canvas, float y, const std::string& text, float size, std::uint32_t colour);
    static void bar(Panels::Canvas& canvas, float y, int percent, std::uint32_t colour);

    /// The card: what it is and how it is, and every button, the ones that cannot be used in grey. Touching
    /// one of those says why on the line under the second row. Every datum and button goes through `canvas`.
    void paintCard(IPlayer& player, int id, const rp::vehicles::DescribeVehicleResponse& menu,
                   const std::string& reason);

    /// Asks for whatever else the chosen action needs.
    /// From the card (`window`), what needs a dialog first closes the window, and the card comes back after.
    void choose(IPlayer& player, rp::core::SessionTicket ticket, int id, const rp::domain::VehicleOption& option,
                bool window = false);

    /// What the card does once an action is over: nothing, update itself if still on screen, or come back.
    enum class Back { No, Refresh, Reopen };

    void use(IPlayer& player, rp::core::SessionTicket ticket, int id, const rp::domain::VehicleOption& option,
             const std::string& targetId = {}, Back back = Back::No);

    /// Money, message and whatever changed in the world.
    void settle(IPlayer& player, const rp::vehicles::VehicleResult& result, bool place);
    void showroom(IPlayer& player);
    void buy(IPlayer& player, rp::core::SessionTicket ticket, const std::string& key);
    std::vector<std::string> describeMine(const std::vector<int>& ids) const;
    void depotWindow(IPlayer& player, rp::core::SessionTicket ticket);

    /// What stands for a place on its GPS card: a car for the dealer, the tow truck, a pump.
    /// Vehicle ids are the game's own; 1686 is the pump pickup model (dev.prineside.com).
    static int modelOfPlace(int kind);

    /// Your vehicles, a card each with its model and name. Choosing one opens its card.
    void showMine(IPlayer& player, rp::core::SessionTicket ticket, std::size_t wantedPage);
    void locate(IPlayer& player, int id);
    void trunk(IPlayer& player, rp::core::SessionTicket ticket, int id, bool opening = true);
    void move(IPlayer& player, rp::core::SessionTicket ticket, int id, const std::string& item, bool intoTrunk);

    PlayerTasks& tasks_;
    rp::infrastructure::VehicleGateway& gateway_;
    Vehicles& vehicles_;
    Spots& spots_;
    Dialogs& dialogs_;
    Hud& hud_;
    Gps& gps_;
    RoleplayChat& chat_;
    PersonalWindow& personal_;
    Hand& hand_;
    Weapons& weapons_;
    bool signed_ = false;
};

}  // namespace rp::features
