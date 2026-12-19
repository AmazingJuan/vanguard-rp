#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace rp::domain {

struct Point {
    float x, y, z;
};

/// In `interior` and `virtualWorld`, -1 means everywhere.
struct SceneryObject {
    int model;
    Point position;
    Point rotation;
    int interior;
    int virtualWorld;
    float streamDistance;
    float drawDistance;
};

struct SceneryLabel {
    std::string text;
    std::uint32_t colour;  // RRGGBBAA
    Point position;
    int interior;
    int virtualWorld;
    float drawDistance;
    bool testLos;
};

struct SceneryPickup {
    int model;
    int type;
    Point position;
    int virtualWorld;
};

struct Scenery {
    std::vector<SceneryObject> objects;
    std::vector<SceneryLabel> labels;
    std::vector<SceneryPickup> pickups;
};

/// Where a thing exists and how close someone must be to get it.
struct Anchor {
    Point at;
    int interior;
    int virtualWorld;
    float range;
};

struct Viewer {
    Point at;
    int interior;
    int virtualWorld;
};

/// Finds what is around someone without looking at the whole map: a flat grid,
/// plus a short list of the things seen from too far to be worth bucketing.
class SceneryIndex {
public:
    static constexpr float kCell = 100.0f;
    static constexpr float kFar = 300.0f;
    /// A shown thing stays a bit beyond its range, so it does not flicker at the edge.
    static constexpr float kKeep = 1.1f;

    SceneryIndex() = default;

    explicit SceneryIndex(std::vector<Anchor> anchors) : anchors_(std::move(anchors)) {
        for (std::size_t i = 0; i < anchors_.size(); ++i) {
            const auto& a = anchors_[i];
            if (a.range > kFar) far_.push_back(static_cast<int>(i));
            else cells_[key(cell(a.at.x), cell(a.at.y))].push_back(static_cast<int>(i));
        }
    }

    /// The ids that `who` should have: in range and the closest first, at most `limit`.
    std::vector<int> around(const Viewer& who, const std::unordered_set<int>& shown,
                            std::size_t limit) const {
        std::vector<std::pair<float, int>> found;
        const auto consider = [&](int id) {
            const Anchor& a = anchors_[id];
            if (a.interior != -1 && a.interior != who.interior) return;
            if (a.virtualWorld != -1 && a.virtualWorld != who.virtualWorld) return;
            const float dx = a.at.x - who.at.x, dy = a.at.y - who.at.y, dz = a.at.z - who.at.z;
            const float distance = dx * dx + dy * dy + dz * dz;
            const float range = shown.count(id) ? a.range * kKeep : a.range;
            if (distance <= range * range) found.emplace_back(distance, id);
        };
        const float reach = kFar * kKeep;
        for (int x = cell(who.at.x - reach); x <= cell(who.at.x + reach); ++x) {
            for (int y = cell(who.at.y - reach); y <= cell(who.at.y + reach); ++y) {
                const auto it = cells_.find(key(x, y));
                if (it == cells_.end()) continue;
                for (int id : it->second) consider(id);
            }
        }
        for (int id : far_) consider(id);

        const auto count = std::min(limit, found.size());
        std::partial_sort(found.begin(), found.begin() + count, found.end());
        std::vector<int> ids;
        ids.reserve(count);
        for (std::size_t i = 0; i < count; ++i) ids.push_back(found[i].second);
        return ids;
    }

private:
    static int cell(float v) { return static_cast<int>(std::floor(v / kCell)); }

    static std::int64_t key(int x, int y) {
        return (static_cast<std::int64_t>(x) << 32) | static_cast<std::uint32_t>(y);
    }

    std::vector<Anchor> anchors_;
    std::unordered_map<std::int64_t, std::vector<int>> cells_;
    std::vector<int> far_;
};

struct SceneryChanges {
    std::vector<int> hide;
    std::vector<int> show;  // closest first
};

/// What to take away and what to add for someone who has `shown`. Additions are
/// capped at `budget` per pass, so arriving somewhere does not flood the client.
inline SceneryChanges sceneryChanges(const SceneryIndex& index, const Viewer& who,
                                     const std::unordered_set<int>& shown, std::size_t limit,
                                     std::size_t budget) {
    const auto wanted = index.around(who, shown, limit);
    const std::unordered_set<int> keep(wanted.begin(), wanted.end());
    SceneryChanges changes;
    for (int id : shown) {
        if (!keep.count(id)) changes.hide.push_back(id);
    }
    for (int id : wanted) {
        if (changes.show.size() == budget) break;
        if (!shown.count(id)) changes.show.push_back(id);
    }
    return changes;
}

}  // namespace rp::domain
