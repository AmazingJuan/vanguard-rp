#pragma once

#include <sdk.hpp>

#include <chrono>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "core/session_registry.hpp"
#include "domain/character.hpp"
#include "domain/door.hpp"
#include "domain/layout.hpp"
#include "domain/money_command.hpp"
#include "domain/spot.hpp"
#include "features/feature.hpp"

namespace rp::infrastructure {
class WorldGateway;
}

namespace rp::features {

class Dialogs;
class Gps;
class Hud;
class Interaction;
class PlayerTasks;
class Spots;

/// Entrances to interiors. F (features/interaction.hpp) goes through, in either direction; a door
/// for sale that will not let you in opens its menu. Managing one is "Esta puerta" in the N window.
class Doors final : public Feature,
                    public PlayerTextEventHandler,
                    public PlayerSpawnEventHandler {
public:
    Doors(PlayerTasks& tasks, rp::infrastructure::WorldGateway& world, Spots& spots, Dialogs& dialogs,
          Interaction& interaction, Hud& hud, Gps& gps);

    /// Every door, and a number that changes whenever the list is loaded again.
    const std::vector<rp::domain::Door>& all() const { return doors_; }
    unsigned version() const { return version_; }

    void attach() override;
    void detach() override;

    /// Loads at startup and retries until the backend answers.
    void onTick(TimePoint now) override;
    bool onPlayerCommandText(IPlayer& player, StringView message) override;
    static rp::domain::Spot spotOf(IPlayer& p);

    /// The shop someone is standing in, if any.
    const rp::domain::Door* shopAround(IPlayer& player) const;

    /// Logging back in inside a door that no longer exists.
    void onPlayerSpawn(IPlayer& player) override;
private:
    /// Through the door beside you, in either direction: what F does.
    void pass(IPlayer& player);

    static constexpr int kArrow = 1318;
    static constexpr int kForSale = 1273;
    static constexpr int kFirstDoorWorld = 1000;

    const rp::domain::Door* find(int id) const;
    rp::domain::Credentials credentials(rp::core::SessionTicket ticket);
    std::string characterOf(rp::core::SessionTicket ticket);
    bool holding(rp::core::SessionTicket ticket) const;

    /// Holds someone still while the client loads the floor under their feet.
    void hold(IPlayer& player);
    void teleport(IPlayer& player, const rp::domain::Spot& to);
    void leave(IPlayer& player);

    /// Takes out whoever stands in the world of a door that is gone.
    void rescue(IPlayer& player, const std::vector<rp::domain::Door>& before);
    void reload();

    /// The arrows and signs of every door; there are few and they change rarely.
    void draw();
    void openMenu(IPlayer&, rp::core::SessionTicket ticket, int doorId);

    /// Asks for whatever else the chosen action needs.
    void choose(IPlayer& player, rp::core::SessionTicket ticket, int doorId,
                const rp::domain::DoorOption& option);
    bool standingAt(IPlayer& player, int doorId);

    void use(rp::core::SessionTicket ticket, int doorId, rp::domain::DoorAction action,
             const std::string& targetId = {}, long long amount = 0);

    /// Staff: a new door where they stand.
    void askName(IPlayer& player);
    void create(IPlayer& player, rp::core::SessionTicket ticket, const std::string& name, int item);

    PlayerTasks& tasks_;
    rp::infrastructure::WorldGateway& world_;
    Spots& spots_;
    Dialogs& dialogs_;
    Interaction& interaction_;
    Hud& hud_;
    Gps& gps_;
    std::vector<rp::domain::Door> doors_;
    std::vector<std::string> interiors_;
    std::vector<std::pair<rp::core::SessionTicket, TimePoint>> thaws_;
    unsigned version_ = 0;
    bool loaded_ = false;
    TimePoint nextLoad_{};
};

}  // namespace rp::features
