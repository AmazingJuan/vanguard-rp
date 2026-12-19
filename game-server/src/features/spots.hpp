#pragma once

#include <sdk.hpp>

#include <Server/Components/Pickups/pickups.hpp>
#include <Server/Components/TextLabels/textlabels.hpp>

#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "domain/spot.hpp"
#include "domain/text_encoding.hpp"
#include "features/feature.hpp"
#include "features/interaction.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

/// The places of the world that say what they do: a pickup and a floating text and, for the
/// ones with something to do, an action. Inside its radius that action is what F does there
/// (features/interaction.hpp ranks it); nothing opens by itself. Every marker of the server is made here.
class Spots final : public Feature {
public:
    struct Def {
        std::string label;           // the floating text, UTF-8 with colour codes (rp::domain::spotText)
        Vector3 position;
        int interior = 0;
        int world = 0;               // markers need a real world; a counter exists once per world
        int model = 1239;            // the information icon
        float labelRange = 20.0f;
        float radius = rp::domain::kSpotRadius;  // inside it, `use` is what F does
        std::string action;          // what F says here ("Ver pedidos"); empty: only a marker
        std::function<void(IPlayer&, rp::core::SessionTicket)> use;  // empty: only a marker
    };

    Spots(PlayerTasks& tasks, IPickupsComponent*& pickups, ITextLabelsComponent*& labels,
          Interaction& interaction)
        : tasks_(tasks), pickups_(pickups), labels_(labels), interaction_(interaction) {}

    /// Replaces everything one feature has put up. The markers appear on the next tick.
    void set(const std::string& group, std::vector<Def> defs) {
        Group& g = groups_[group];
        g.defs = std::move(defs);
        g.dirty = true;
    }

    /// Spots offer nothing to someone this says is busy (fishing, in a skill test...).
    void blockWhen(std::function<bool(IPlayer&)> busy) { blockers_.push_back(std::move(busy)); }

    void attach() override {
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

    /// Puts up the markers that changed.
    void onTick(TimePoint) override { build(); }

private:
    struct Group {
        std::vector<Def> defs;
        std::vector<int> pickups, labels;
        bool dirty = false;
    };

    static rp::domain::Where whereIs(IPlayer& player) {
        const Vector3 at = player.getPosition();
        return {at.x, at.y, at.z, static_cast<int>(player.getInterior()), player.getVirtualWorld()};
    }

    static rp::domain::SpotShape shapeOf(const Def& def) {
        return {def.position.x, def.position.y, def.position.z, def.interior, def.world, def.radius};
    }

    bool busy(IPlayer& player) {
        for (const auto& busy : blockers_) {
            if (busy(player)) return true;
        }
        return false;
    }

    /// Puts up the markers of the groups that changed.
    void build() {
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

    PlayerTasks& tasks_;
    IPickupsComponent*& pickups_;
    ITextLabelsComponent*& labels_;
    Interaction& interaction_;
    std::unordered_map<std::string, Group> groups_;
    std::vector<std::function<bool(IPlayer&)>> blockers_;
};

}  // namespace rp::features
