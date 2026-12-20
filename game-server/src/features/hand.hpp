#pragma once

#include <sdk.hpp>

#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "features/feature.hpp"

namespace rp::features {

class PlayerTasks;

/// What each person is seen holding. The backend says what it is; this only shows it, on foot.
class Hand final : public Feature, public PlayerChangeEventHandler {
public:
    explicit Hand(PlayerTasks& tasks) : tasks_(tasks) {}
    void attach() override;
    void detach() override;
    void onJoin(IPlayer& player) override { forget(player.getID()); }
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { forget(player.getID()); }
    void onPlayerStateChange(IPlayer& player, PlayerState state, PlayerState) override;

    /// What they carry in the hand from now on; 0 for nothing. Only with what the backend answered:
    /// what is seen here is always what the bag says.
    void hold(IPlayer& player, int model);

    /// Told whenever what is in the hand changes, with its model.
    void onChange(std::function<void(IPlayer&, int)> changed) { changed_ = std::move(changed); }

    /// A weapon is out: what was in the hand is not seen until it is put away.
    void weaponOut(IPlayer& player, bool out);

private:
    void draw(IPlayer& player);

    void forget(int id) {
        held_.erase(id);
        armed_.erase(id);
    }

    static constexpr int kSlot = 9;
    static constexpr int kRightHand = 6;

    PlayerTasks& tasks_;
    std::unordered_map<int, int> held_;  // model, by player
    std::unordered_set<int> armed_;      // with a weapon out
    std::function<void(IPlayer&, int)> changed_;
};

}  // namespace rp::features
