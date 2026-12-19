#pragma once

#include <sdk.hpp>

#include <Server/Components/Objects/objects.hpp>
#include <Server/Components/Pickups/pickups.hpp>
#include <Server/Components/TextLabels/textlabels.hpp>

#include <chrono>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "domain/scenery.hpp"
#include "domain/text_encoding.hpp"
#include "features/feature.hpp"

namespace rp::core {
class PlayerSession;
}

namespace rp::infrastructure {
class SceneryGateway;
}

namespace rp::features {

class PlayerTasks;

/// The mapping of the map files. Objects and texts exist only for whoever is near,
/// because the client can hold few of them; pickups are streamed by open.mp itself.
class Scenery final : public Feature, public PlayerTextEventHandler {
public:
    Scenery(PlayerTasks& tasks, rp::infrastructure::SceneryGateway& gateway, IPickupsComponent*& pickups);
    void attach() override;
    void detach() override;

    /// Loads at startup and retries until the backend answers; then follows people.
    void onTick(TimePoint now) override;

    // A new connection starts with nothing: what the previous one had is gone.
    void onJoin(IPlayer& player) override { views_.erase(player.getID()); }
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { views_.erase(player.getID()); }

    bool onPlayerCommandText(IPlayer& player, StringView message) override;

private:
    /// Below what the client can hold (1000 objects, 1024 texts), leaving room for the rest.
    static constexpr std::size_t kMaxObjects = 900;
    static constexpr std::size_t kMaxLabels = 500;
    static constexpr std::size_t kPerPass = 100;

    /// What one player has: index in the scenery -> id given by open.mp.
    struct Shown {
        std::unordered_set<int> ids;
        std::unordered_map<int, int> handles;
    };
    struct View {
        Shown objects;
        Shown labels;
    };

    /// Replaces the whole scenery.
    void apply(rp::domain::Scenery scenery);
    void clear(IPlayer& player);
    void stream(IPlayer& player);

    template <typename Pool, typename Create>
    static void update(Shown& shown, const rp::domain::SceneryIndex& index, const rp::domain::Viewer& viewer,
                       std::size_t limit, Pool& pool, Create create) {
        const auto changes = rp::domain::sceneryChanges(index, viewer, shown.ids, limit, kPerPass);
        for (int i : changes.hide) {
            pool.release(shown.handles[i]);
            shown.handles.erase(i);
            shown.ids.erase(i);
        }
        for (int i : changes.show) {
            const int handle = create(i);
            if (handle < 0) break;  // the pool is full: try again on the next pass
            shown.handles.emplace(i, handle);
            shown.ids.insert(i);
        }
    }

    PlayerTasks& tasks_;
    rp::infrastructure::SceneryGateway& gateway_;
    IPickupsComponent*& pickups_;
    rp::domain::Scenery scenery_;
    rp::domain::SceneryIndex objectIndex_;
    rp::domain::SceneryIndex labelIndex_;
    std::unordered_map<int, View> views_;
    std::vector<int> pickupIds_;
    bool loaded_ = false;
    TimePoint nextLoad_{};
    TimePoint nextPass_{};
};

}  // namespace rp::features
