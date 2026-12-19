#pragma once

#include <sdk.hpp>

#include <Server/Components/Pickups/pickups.hpp>
#include <Server/Components/TextLabels/textlabels.hpp>

#include <chrono>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "domain/spot.hpp"
#include "domain/text_encoding.hpp"
#include "features/dialogs.hpp"
#include "features/feature.hpp"
#include "features/interaction.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

/// The places of the world that say what they do: a pickup and a floating text, and, for the
/// ones with something to do, a callback that runs once when a person on foot steps in.
/// It runs again only after they have left; arriving by spawn, teleport or door, or being
/// inside while a window was up, never counts. Every marker of the server is made here.
class Spots final : public Feature {
public:
    struct Def {
        std::string label;           // the floating text, UTF-8 with colour codes (rp::domain::spotText)
        Vector3 position;
        int interior = 0;
        int world = 0;               // markers need a real world; a counter exists once per world
        int model = 1239;            // the information icon
        float labelRange = 20.0f;
        float radius = 3.0f;         // stepping inside runs onEnter
        float exitRadius = 4.5f;     // and it is armed again only past this
        std::string action;          // its line in the hold-Y list, when there is one
        std::function<void(IPlayer&, rp::core::SessionTicket)> onEnter;  // empty: only a marker
    };

    Spots(PlayerTasks& tasks, IPickupsComponent*& pickups, ITextLabelsComponent*& labels, Dialogs& dialogs,
          Interaction& interaction)
        : tasks_(tasks), pickups_(pickups), labels_(labels), dialogs_(dialogs), interaction_(interaction) {}

    /// Replaces everything one feature has put up. The markers appear on the next tick.
    void set(const std::string& group, std::vector<Def> defs) {
        Group& g = groups_[group];
        g.defs = std::move(defs);
        g.dirty = true;
        ++revision_;
    }

    /// Spots do not run for someone this says is busy (fishing, in a skill test...).
    void blockWhen(std::function<bool(IPlayer&)> busy) { blockers_.push_back(std::move(busy)); }

    void attach() override {
        // The same actions, by hand, for whoever holds Y inside one.
        interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
            const rp::domain::Where at = whereIs(player);
            for (const auto& [name, group] : groups_) {
                for (const auto& def : group.defs) {
                    if (!def.onEnter || def.action.empty() || !rp::domain::within(shapeOf(def, 0), at, def.radius)) continue;
                    options.push_back({def.action, def.onEnter});
                }
            }
        });
    }

    void onTick(TimePoint now) override {
        build();
        if (now - last_ < std::chrono::milliseconds(200)) return;
        last_ = now;
        if (shapesRevision_ != revision_) collect();
        if (shapes_.empty()) return;
        for (IPlayer* player : tasks_.core.getPlayers().players()) {
            const auto ticket = tasks_.inWorld(player->getID());
            if (!ticket) continue;
            Watching& w = watching_[player->getID()];
            const rp::domain::Where at = whereIs(*player);
            if (w.revision == revision_ && w.watch.unchanged(at)) continue;  // standing still: nothing can have changed
            w.revision = revision_;
            const int id = w.watch.step(shapes_, at, mayAct(*player));
            if (id < 0) continue;
            const auto it = callbacks_.find(id);
            if (it != callbacks_.end() && it->second) it->second(*player, *ticket);
        }
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { watching_.erase(player.getID()); }

private:
    struct Group {
        std::vector<Def> defs;
        std::vector<int> pickups, labels;
        bool dirty = false;
    };

    struct Watching {
        rp::domain::SpotWatch watch;
        unsigned revision = 0;
    };

    static rp::domain::Where whereIs(IPlayer& player) {
        const Vector3 at = player.getPosition();
        return {at.x, at.y, at.z, static_cast<int>(player.getInterior()), player.getVirtualWorld()};
    }

    static rp::domain::SpotShape shapeOf(const Def& def, int id) {
        return {id, def.position.x, def.position.y, def.position.z, def.interior, def.world, def.radius, def.exitRadius};
    }

    /// On foot, alive, with nothing on screen and nothing under way.
    bool mayAct(IPlayer& player) {
        if (player.getState() != PlayerState_OnFoot || dialogs_.isOpen(player)) return false;
        for (const auto& busy : blockers_) {
            if (busy(player)) return false;
        }
        return true;
    }

    void collect() {
        shapes_.clear();
        callbacks_.clear();
        int id = 0;
        for (const auto& [name, group] : groups_) {
            for (const auto& def : group.defs) {
                if (!def.onEnter) continue;
                shapes_.push_back(shapeOf(def, ++id));
                callbacks_[id] = def.onEnter;
            }
        }
        shapesRevision_ = revision_;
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
    Dialogs& dialogs_;
    Interaction& interaction_;
    std::unordered_map<std::string, Group> groups_;
    std::vector<std::function<bool(IPlayer&)>> blockers_;
    std::vector<rp::domain::SpotShape> shapes_;
    std::unordered_map<int, std::function<void(IPlayer&, rp::core::SessionTicket)>> callbacks_;
    std::unordered_map<int, Watching> watching_;
    unsigned revision_ = 1, shapesRevision_ = 0;
    TimePoint last_{};
};

}  // namespace rp::features
