#include "features/lying_objects.hpp"

#include <Server/Components/Objects/objects.hpp>

#include <algorithm>
#include <unordered_set>

#include "domain/lying.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

void LyingObjects::onTick(TimePoint now) {
    if (now < nextPass_) return;
    nextPass_ = now + std::chrono::milliseconds(250);
    for (IPlayer* player : tasks_.core.getPlayers().players()) {
        if (tasks_.inWorld(player->getID())) stream(*player);
    }
}

void LyingObjects::stream(IPlayer& player) {
    auto& shown = shown_[player.getID()];
    if (items_.empty() && shown.empty()) return;
    auto* objects = queryExtension<IPlayerObjectData>(player);
    if (!objects) return;
    std::unordered_set<int> before;
    for (const auto& [id, object] : shown) before.insert(id);
    const Vector3 at = player.getPosition();
    const auto wanted = rp::domain::lyingAround(
        items_, {{at.x, at.y, at.z}, static_cast<int>(player.getInterior()), player.getVirtualWorld()}, before, kRange, kMax);

    const std::unordered_set<int> keep(wanted.begin(), wanted.end());
    for (auto it = shown.begin(); it != shown.end();) {
        if (keep.count(it->first)) {
            ++it;
            continue;
        }
        objects->release(it->second);
        it = shown.erase(it);
    }
    for (const int id : wanted) {
        if (shown.count(id)) continue;
        const auto item = std::find_if(items_.begin(), items_.end(), [id](const auto& i) { return i.id == id; });
        const auto resting = rp::domain::restingOf(*item);
        IPlayerObject* made = objects->create(item->model, {resting.at.x, resting.at.y, resting.at.z},
                                              {resting.rotation.x, resting.rotation.y, resting.rotation.z});
        if (!made) return;  // no room: the next pass tries again
        shown.emplace(id, made->getID());
    }
}

}  // namespace rp::features
