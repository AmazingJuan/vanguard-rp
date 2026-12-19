#pragma once

#include <sdk.hpp>

#include <Server/Components/Checkpoints/checkpoints.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "domain/item.hpp"
#include "domain/layout.hpp"
#include "domain/theme.hpp"
#include "features/feature.hpp"

namespace rp::core {
class PlayerSession;
}

namespace rp::features {

class Hud;
class PersonalWindow;
class PlayerTasks;

struct Place {
    std::string name;
    Vector3 position;
    /// What the card shows: a building or an object of the game that stands for the place.
    int model = 1239;  // the information icon
    float zoom = 1.0f;  // of the preview; above 1 shows more of a big model
};

/// Marks a place on the radar and says how far it is. Only one mark at a time,
/// shared with anything else that needs to send someone somewhere.
class Gps final : public Feature, public PlayerCheckpointEventHandler, public PlayerTextEventHandler {
public:
    /// Adds the places that exist right now, as seen from outdoors.
    using Source = std::function<void(std::vector<Place>&)>;
    using Arrival = std::function<void(IPlayer&)>;

    Gps(PlayerTasks& tasks, ICheckpointsComponent*& component, PersonalWindow& personal, Hud& hud);

    void add(Source source) { sources_.push_back(std::move(source)); }

    /// Every place known right now.
    std::vector<Place> places() const;
    void attach() override;
    void detach() override;
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override;

    /// `onArrive` runs once when the player steps on the mark. A new mark replaces the old one.
    void guideTo(IPlayer& player, const Place& place, Arrival onArrive = {});

    /// Whether something is being guided to right now.
    bool marked(IPlayer& player) const { return marks_.count(player.getID()) > 0; }

    void clear(IPlayer& player);
    void onTick(TimePoint now) override;
    void onPlayerEnterCheckpoint(IPlayer& player) override;
    bool onPlayerCommandText(IPlayer& player, StringView message) override;

private:
    static constexpr float kRadius = 3.0f;

    struct Mark {
        Place place;
        Arrival onArrive;
    };

    /// The section: a card for every place, the nearest first, a page at a time.
    void showPlaces(IPlayer& player, std::size_t wantedPage);
    void refresh(IPlayer& player, const Place& place);

    PlayerTasks& tasks_;
    ICheckpointsComponent*& component_;
    PersonalWindow& personal_;
    Hud& hud_;
    std::vector<Source> sources_;
    std::unordered_map<int, Mark> marks_;
    TimePoint lastRefresh_{};
};

}  // namespace rp::features
