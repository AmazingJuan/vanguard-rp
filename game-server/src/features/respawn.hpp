#pragma once

#include <sdk.hpp>

#include <Server/Components/Classes/classes.hpp>

#include <unordered_map>
#include <unordered_set>

#include "domain/character.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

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

    void attach() override {
        tasks_.core.getPlayers().getPlayerSpawnDispatcher().addEventHandler(this);
        tasks_.core.getPlayers().getPlayerDamageDispatcher().addEventHandler(this);
        if (classes_) classes_->getEventDispatcher().addEventHandler(this);
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerSpawnDispatcher().removeEventHandler(this);
        tasks_.core.getPlayers().getPlayerDamageDispatcher().removeEventHandler(this);
        if (classes_) classes_->getEventDispatcher().removeEventHandler(this);
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override {
        points_.erase(player.getID());
        dead_.erase(player.getID());
    }

    void onPlayerDeath(IPlayer& player, IPlayer*, int) override { dead_.insert(player.getID()); }

    /// Called once the character is in the world; from then on deaths lead to `at`.
    void remember(rp::core::SessionTicket ticket, int skin, const rp::domain::SpawnPoint& at) {
        points_[ticket.playerId] = {ticket, skin, at};
    }

    /// New clothes: deaths bring them back wearing these.
    void dress(IPlayer& player, int skin) {
        player.setSkin(skin);
        const auto it = points_.find(player.getID());
        if (it != points_.end()) it->second.skin = skin;
    }

    static void setSpawn(IPlayer& player, int skin, Vector3 position, float angle) {
        if (auto* classData = queryExtension<IPlayerClassData>(player)) {
            classData->setSpawnInfo(PlayerClass(skin, TEAM_NONE, position, angle, WeaponSlots{}));
        }
    }

    bool onPlayerRequestClass(IPlayer& player, unsigned int) override {
        const auto it = points_.find(player.getID());
        if (it == points_.end()) return true;  // still logging in
        const auto& [ticket, skin, at] = it->second;
        setSpawn(player, skin, {at.x, at.y, at.z}, at.angle);
        // Next tick: open.mp still has to answer this request.
        tasks_.io.dispatch([] {}, [this, ticket = ticket] {
            if (!tasks_.sessions.find(ticket)) return;
            if (IPlayer* p = tasks_.core.getPlayers().get(ticket.playerId)) p->spawn();
        });
        return true;
    }

    /// Spawn info carries neither interior nor virtual world. Only after dying: the
    /// first spawn restores the ones the character was saved with.
    void onPlayerSpawn(IPlayer& player) override {
        if (!dead_.erase(player.getID())) return;
        tasks_.watch(player.getID()).expectMove(Time::now());
        tasks_.watch(player.getID()).grant({100.0f, 0.0f}, Time::now());
        player.setInterior(0);
        player.setVirtualWorld(0);
    }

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
