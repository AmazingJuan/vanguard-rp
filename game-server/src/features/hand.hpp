#pragma once

#include <sdk.hpp>

#include <unordered_map>

#include "features/feature.hpp"

namespace rp::features {

class PlayerTasks;

/// What each person is seen holding. The backend says what it is; this only shows it, on foot.
class Hand final : public Feature, public PlayerChangeEventHandler {
public:
    explicit Hand(PlayerTasks& tasks) : tasks_(tasks) {}
    void attach() override;
    void detach() override;
    void onJoin(IPlayer& player) override { held_.erase(player.getID()); }
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { held_.erase(player.getID()); }
    void onPlayerStateChange(IPlayer& player, PlayerState state, PlayerState) override;

    /// What they carry in the hand from now on; 0 for nothing. Only with what the backend answered:
    /// what is seen here is always what the bag says.
    void hold(IPlayer& player, int model);

private:
    void draw(IPlayer& player);

    static constexpr int kSlot = 9;
    static constexpr int kRightHand = 6;

    PlayerTasks& tasks_;
    std::unordered_map<int, int> held_;  // model, by player
};

}  // namespace rp::features
