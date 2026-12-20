#pragma once

#include <sdk.hpp>

#include <unordered_map>
#include <utility>
#include <vector>

#include "domain/item.hpp"
#include "features/feature.hpp"

namespace rp::features {

class PlayerTasks;

/// The crates and weapons on the ground, as objects that stay still. Each person has only those around them:
/// the game does not hide objects by distance or by world, and the client can hold few.
class LyingObjects final : public Feature {
public:
    explicit LyingObjects(PlayerTasks& tasks) : tasks_(tasks) {}

    /// Everything on the ground now. What was already there is not touched.
    void set(std::vector<rp::domain::GroundItem> items) {
        items_ = std::move(items);
        nextPass_ = {};
    }

    void onTick(TimePoint now) override;
    // A new connection starts with nothing: what the previous one had is gone.
    void onJoin(IPlayer& player) override { shown_.erase(player.getID()); }
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { shown_.erase(player.getID()); }

private:
    static constexpr float kRange = 60.0f;
    static constexpr std::size_t kMax = 80;  // with the 900 of the scenery, below the 1000 of the client

    void stream(IPlayer& player);

    PlayerTasks& tasks_;
    std::vector<rp::domain::GroundItem> items_;
    std::unordered_map<int, std::unordered_map<int, int>> shown_;  // by player: id on the ground -> object
    TimePoint nextPass_{};
};

}  // namespace rp::features
