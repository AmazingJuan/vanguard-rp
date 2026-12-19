#pragma once

#include <sdk.hpp>

#include <Server/Components/Classes/classes.hpp>

#include <unordered_map>
#include <unordered_set>

#include "core/session_registry.hpp"
#include "domain/character.hpp"
#include "features/feature.hpp"

namespace rp::core {
class PlayerSession;
}

namespace rp::features {

class PlayerTasks;

/// Brings a dead player back where the backend says.
///
/// A few seconds after dying the client asks for a class. No classes are defined,
/// so we answer with the character's respawn point and spawn the player at once.
class Respawn final : public Feature,
                      public ClassEventHandler,
                      public PlayerSpawnEventHandler,
                      public PlayerDamageEventHandler {
public:
    Respawn(PlayerTasks& tasks, IClassesComponent* classes) : tasks_(tasks), classes_(classes) {}

    void attach() override;
    void detach() override;
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override;

    void onPlayerDeath(IPlayer& player, IPlayer*, int) override { dead_.insert(player.getID()); }

    /// Called once the character is in the world; from then on deaths lead to `at`.
    void remember(rp::core::SessionTicket ticket, int skin, const rp::domain::SpawnPoint& at);

    /// New clothes: deaths bring them back wearing these.
    void dress(IPlayer& player, int skin);
    static void setSpawn(IPlayer& player, int skin, Vector3 position, float angle);
    bool onPlayerRequestClass(IPlayer& player, unsigned int) override;

    /// Spawn info carries neither interior nor virtual world. Only after dying: the
    /// first spawn restores the ones the character was saved with.
    void onPlayerSpawn(IPlayer& player) override;

private:
    struct Point {
        rp::core::SessionTicket ticket;
        int skin;
        rp::domain::SpawnPoint at;
    };

    PlayerTasks& tasks_;
    IClassesComponent* classes_;
    std::unordered_map<int, Point> points_;
    std::unordered_set<int> dead_;
};

}  // namespace rp::features
