#include "features/proximity.hpp"

#include "features/player_tasks.hpp"

namespace rp::features {

bool within(const Vector3& a, const Vector3& b, float reach) {
    const Vector3 d = a - b;
    return d.x * d.x + d.y * d.y + d.z * d.z <= reach * reach;
}

bool nextTo(IPlayer& a, IPlayer& b, float reach) {
    return a.getInterior() == b.getInterior() && a.getVirtualWorld() == b.getVirtualWorld() &&
           within(a.getPosition(), b.getPosition(), reach);
}

std::vector<Neighbour> neighbours(PlayerTasks& tasks, IPlayer& player) {
    std::vector<Neighbour> found;
    for (IPlayer* other : tasks.core.getPlayers().players()) {
        if (other == &player || !nextTo(player, *other)) continue;
        if (const auto ticket = tasks.inWorld(other->getID())) {
            const StringView name = other->getName();
            found.push_back({*ticket, std::string(name.data(), name.size())});
        }
    }
    return found;
}

}  // namespace rp::features
