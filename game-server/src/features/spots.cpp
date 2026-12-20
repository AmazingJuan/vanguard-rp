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

std::string Spots::keyOf(const Def& def) {
    std::string key;
    for (const float part : {def.position.x, def.position.y, def.position.z, def.labelRange}) {
        key += '|' + std::to_string(part);
    }
    return key + '|' + std::to_string(def.world) + '|' + std::to_string(def.model);
}

Spots::Marker Spots::putUp(const Def& def) {
    Marker marker{keyOf(def), def.label};
    // Type 1 shows the model and nothing happens on touching it. Not "static":
    // open.mp never releases static pickups.
    if (def.model) {
        if (IPickup* p = pickups_->create(def.model, 1, def.position, def.world, false)) marker.pickup = p->getID();
    }
    const auto text = rp::domain::utf8ToClient(def.label);
    if (ITextLabel* l = labels_->create(StringView(text.data(), text.size()), Colour::White(),
                                        {def.position.x, def.position.y, def.position.z + 0.6f},
                                        def.labelRange, def.world, true)) {
        marker.label = l->getID();
    }
    return marker;
}

void Spots::build() {
    for (auto& [name, group] : groups_) {
        if (!group.dirty || !pickups_ || !labels_) continue;
        group.dirty = false;
        std::vector<std::string> up, wanted;
        for (const auto& marker : group.markers) up.push_back(marker.key);
        for (const auto& def : group.defs) wanted.push_back(keyOf(def));
        const auto kept = rp::domain::markersKept(up, wanted);

        std::vector<bool> stays(up.size(), false);
        for (const int i : kept) if (i >= 0) stays[i] = true;
        for (std::size_t i = 0; i < up.size(); ++i) {
            if (stays[i]) continue;
            if (group.markers[i].pickup >= 0) pickups_->release(group.markers[i].pickup);
            if (group.markers[i].label >= 0) labels_->release(group.markers[i].label);
        }
        std::vector<Marker> markers;
        for (std::size_t i = 0; i < kept.size(); ++i) {
            const Def& def = group.defs[i];
            markers.push_back(kept[i] >= 0 ? group.markers[kept[i]] : putUp(def));
            Marker& marker = markers.back();
            if (marker.text == def.label) continue;
            marker.text = def.label;
            const auto text = rp::domain::utf8ToClient(def.label);
            if (ITextLabel* label = labels_->get(marker.label)) label->setText(StringView(text.data(), text.size()));
        }
        group.markers = std::move(markers);
    }
}

}  // namespace rp::features
