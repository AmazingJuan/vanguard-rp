#include "features/spots.hpp"

#include "domain/interaction_rank.hpp"
#include "features/interaction.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

Spots::Spots(PlayerTasks& tasks, IPickupsComponent*& pickups, ITextLabelsComponent*& labels,
             Interaction& interaction)
    : tasks_(tasks), pickups_(pickups), labels_(labels), interaction_(interaction) {}

void Spots::set(const std::string& group, std::vector<Def> defs) {
    Group& g = groups_[group];
    g.defs = std::move(defs);
    g.dirty = true;
}

void Spots::attach() {
    interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
        if (busy(player)) return;
        const rp::domain::Where at = whereIs(player);
        for (const auto& [name, group] : groups_) {
            for (const auto& def : group.defs) {
                const auto shape = shapeOf(def);
                if (!def.use || def.action.empty() || !rp::domain::within(shape, at)) continue;
                options.push_back({def.action, def.use, rp::domain::Role::Primary, rp::domain::priority::kSpot,
                                   rp::domain::distanceTo(shape, at)});
            }
        }
    });
}

rp::domain::Where Spots::whereIs(IPlayer& player) {
    const Vector3 at = player.getPosition();
    return {at.x, at.y, at.z, static_cast<int>(player.getInterior()), player.getVirtualWorld()};
}

rp::domain::SpotShape Spots::shapeOf(const Def& def) {
    return {def.position.x, def.position.y, def.position.z, def.interior, def.world, def.radius};
}

bool Spots::busy(IPlayer& player) {
    for (const auto& busy : blockers_) {
        if (busy(player)) return true;
    }
    return false;
}

void Spots::build() {
    for (auto& [name, group] : groups_) {
        if (!group.dirty || !pickups_ || !labels_) continue;
        group.dirty = false;
        for (int id : group.pickups) pickups_->release(id);
        for (int id : group.labels) labels_->release(id);
        group.pickups.clear();
        group.labels.clear();
        for (const auto& def : group.defs) {
            // Type 1 shows the model and nothing happens on touching it. Not "static":
            // open.mp never releases static pickups.
            if (IPickup* p = pickups_->create(def.model, 1, def.position, def.world, false)) {
                group.pickups.push_back(p->getID());
            }
            const auto text = rp::domain::utf8ToClient(def.label);
            if (ITextLabel* l = labels_->create(StringView(text.data(), text.size()), Colour::White(),
                                                {def.position.x, def.position.y, def.position.z + 0.6f},
                                                def.labelRange, def.world, true)) {
                group.labels.push_back(l->getID());
            }
        }
    }
}

}  // namespace rp::features
