#pragma once

#include <sdk.hpp>

#include <Server/Components/Pickups/pickups.hpp>
#include <Server/Components/TextLabels/textlabels.hpp>

#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/session_registry.hpp"
#include "domain/spot.hpp"
#include "domain/text_encoding.hpp"
#include "features/feature.hpp"

namespace rp::features {

class Interaction;
class PlayerTasks;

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
        int model = 1239;            // the information icon; 0 for only the text
        float labelRange = 20.0f;
        float radius = rp::domain::kSpotRadius;  // inside it, `use` is what F does
        std::string action;          // what F says here ("Ver pedidos"); empty: only a marker
        std::function<void(IPlayer&, rp::core::SessionTicket)> use;  // empty: only a marker
    };

    Spots(PlayerTasks& tasks, IPickupsComponent*& pickups, ITextLabelsComponent*& labels,
          Interaction& interaction);

    /// Replaces everything one feature has put up. The markers appear on the next tick.
    void set(const std::string& group, std::vector<Def> defs);

    /// Spots offer nothing to someone this says is busy (fishing, in a skill test...).
    void blockWhen(std::function<bool(IPlayer&)> busy) { blockers_.push_back(std::move(busy)); }

    void attach() override;

    /// Puts up the markers that changed.
    void onTick(TimePoint) override { build(); }

private:
    /// What is in the world for a spot; -1 for what could not be made.
    struct Marker {
        std::string key;   // where it is and its model
        std::string text;  // changes in place: a crate with one thing less is the same crate
        int pickup = -1;
        int label = -1;
    };

    struct Group {
        std::vector<Def> defs;
        std::vector<Marker> markers;
        bool dirty = false;
    };

    static rp::domain::Where whereIs(IPlayer& player);
    static rp::domain::SpotShape shapeOf(const Def& def);
    bool busy(IPlayer& player);

    static std::string keyOf(const Def& def);
    Marker putUp(const Def& def);

    /// Puts up the markers that are new in the groups that changed, and takes down those that are gone.
    void build();

    PlayerTasks& tasks_;
    IPickupsComponent*& pickups_;
    ITextLabelsComponent*& labels_;
    Interaction& interaction_;
    std::unordered_map<std::string, Group> groups_;
    std::vector<std::function<bool(IPlayer&)>> blockers_;
};

}  // namespace rp::features
