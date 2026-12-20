#pragma once

#include <sdk.hpp>

#include <chrono>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/session_registry.hpp"
#include "domain/character.hpp"
#include "domain/crate.hpp"
#include "domain/item.hpp"
#include "domain/weapon.hpp"
#include "features/feature.hpp"

namespace rp::infrastructure {
class InventoryGateway;
}

namespace rp::features {

class Dialogs;
class Hand;
class Hud;
class PlayerTasks;

/// The weapons of the bag in the game's own slots: the wheel changes between them, the long one is seen on
/// the back, and the one that is out falls on dying. The backend says which there are; the bullets spent are
/// counted here and written down before anything happens to a weapon.
class Weapons final : public Feature,
                      public PlayerUpdateEventHandler,
                      public PlayerSpawnEventHandler,
                      public PlayerDamageEventHandler,
                      public PlayerChangeEventHandler,
                      public PlayerTextEventHandler {
public:
    using Then = std::function<void(IPlayer&, rp::core::SessionTicket)>;

    Weapons(PlayerTasks& tasks, rp::infrastructure::InventoryGateway& inventory, Hand& hand, Hud& hud, Dialogs& dialogs)
        : tasks_(tasks), inventory_(inventory), hand_(hand), hud_(hud), dialogs_(dialogs) {}

    void attach() override;
    void detach() override;
    void onTick(TimePoint now) override;
    void onJoin(IPlayer& player) override { carried_.erase(player.getID()); }
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { carried_.erase(player.getID()); }
    bool onPlayerUpdate(IPlayer& player, TimePoint now) override;
    void onPlayerSpawn(IPlayer& player) override;
    void onPlayerDeath(IPlayer& player, IPlayer* killer, int reason) override;
    void onPlayerStateChange(IPlayer& player, PlayerState, PlayerState) override { showBack(player); }
    bool onPlayerCommandText(IPlayer& player, StringView message) override;

    /// Asks the backend what they carry and gives them that. `then` runs once they have it.
    void sync(rp::core::SessionTicket ticket, Then then = nullptr);

    /// Writes down the bullets spent so far: run it off the main thread, before whatever moves a weapon.
    std::function<void()> saver(IPlayer& player, const rp::core::PlayerSession& session) const;

    /// Takes one out. It has to have bullets: the game forgets an empty weapon.
    void arm(IPlayer& player, const std::string& key);
    void putAway(IPlayer& player);

    /// With both arms busy there is no weapon to take out, not even with the wheel; afterwards they get them back.
    void suspend(IPlayer& player, bool suspended);

    /// The item key of the one that is out, or empty.
    std::string drawn(IPlayer& player) const;

    /// Says in the bag how many bullets each one has and which is out.
    void describe(IPlayer& player, rp::domain::Bag& bag) const;

    /// Runs when a weapon fell to the ground, to show it.
    void onFell(std::function<void()> fell) { fell_ = std::move(fell); }

    bool allows(IPlayer& player, int gameId, TimePoint now) const;
    /// Gives them again exactly what they should have.
    void restore(IPlayer& player);

private:
    struct Carried {
        rp::domain::Arsenal arsenal;
        bool suspended = false;   // the client has none of them for now
        int seen = 0;             // the weapon last seen out
        int chosen = 0;           // what we put in their hands, believed until `chosenUntil`
        TimePoint chosenUntil{};
        TimePoint nextCount{};
    };

    static constexpr int kBackSlot = 8;
    static constexpr int kSpine = 1;

    int out(IPlayer& player) const;
    void choose(IPlayer& player, int gameId);
    void count(IPlayer& player, Carried& carried, TimePoint now);
    void showBack(IPlayer& player);
    void openWorkshop(rp::core::SessionTicket ticket);
    void openWorkshop(IPlayer& player, const std::vector<rp::domain::Item>& made, rp::domain::Made which);
    void make(rp::core::SessionTicket ticket, const std::string& key);

    PlayerTasks& tasks_;
    rp::infrastructure::InventoryGateway& inventory_;
    Hand& hand_;
    Hud& hud_;
    Dialogs& dialogs_;
    std::unordered_map<int, Carried> carried_;
    TimePoint nextSave_{};
    std::function<void()> fell_;
};

}  // namespace rp::features
