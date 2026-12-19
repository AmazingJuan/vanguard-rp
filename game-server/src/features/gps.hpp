#pragma once

#include <sdk.hpp>

#include <Server/Components/Checkpoints/checkpoints.hpp>

#include <chrono>
#include <cmath>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "features/dialogs.hpp"
#include "features/feature.hpp"
#include "features/hud.hpp"
#include "features/interaction.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

struct Place {
    std::string name;
    Vector3 position;
};

/// Marks a place on the radar and says how far it is. Only one mark at a time,
/// shared with anything else that needs to send someone somewhere.
class Gps final : public Feature, public PlayerCheckpointEventHandler, public PlayerTextEventHandler {
public:
    /// Adds the places that exist right now, as seen from outdoors.
    using Source = std::function<void(std::vector<Place>&)>;
    using Arrival = std::function<void(IPlayer&)>;

    Gps(PlayerTasks& tasks, ICheckpointsComponent*& component, Dialogs& dialogs, Hud& hud,
        Interaction& interaction)
        : tasks_(tasks), component_(component), dialogs_(dialogs), hud_(hud), interaction_(interaction) {}

    void add(Source source) { sources_.push_back(std::move(source)); }

    /// Every place known right now.
    std::vector<Place> places() const {
        std::vector<Place> all;
        for (const auto& source : sources_) source(all);
        return all;
    }

    void attach() override {
        if (component_) component_->getEventDispatcher().addEventHandler(this);
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
        interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
            options.push_back({"GPS: ir a un sitio",
                               [this](IPlayer& p, rp::core::SessionTicket) { choose(p); }, rp::domain::Role::General});
            if (marks_.count(player.getID())) {
                options.push_back({"GPS: quitar la marca",
                                   [this](IPlayer& p, rp::core::SessionTicket) { clear(p); }, rp::domain::Role::General});
            }
        });
    }

    void detach() override {
        if (component_) component_->getEventDispatcher().removeEventHandler(this);
        tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override {
        marks_.erase(player.getID());
    }

    /// `onArrive` runs once when the player steps on the mark. A new mark replaces the old one.
    void guideTo(IPlayer& player, const Place& place, Arrival onArrive = {}) {
        auto* data = queryExtension<IPlayerCheckpointData>(player);
        if (!data) return;
        ICheckpointData& checkpoint = data->getCheckpoint();
        checkpoint.disable();
        checkpoint.setPosition(place.position);
        checkpoint.setRadius(kRadius);
        checkpoint.enable();
        marks_.insert_or_assign(player.getID(), Mark{place, std::move(onArrive)});
        refresh(player, place);
    }

    /// Whether something is being guided to right now.
    bool marked(IPlayer& player) const { return marks_.count(player.getID()) > 0; }

    void clear(IPlayer& player) {
        if (!marks_.erase(player.getID())) return;
        if (auto* data = queryExtension<IPlayerCheckpointData>(player)) data->getCheckpoint().disable();
        hud_.guide(player, "");
    }

    void onTick(TimePoint now) override {
        if (now - lastRefresh_ < std::chrono::seconds(1)) return;
        lastRefresh_ = now;
        for (const auto& [id, mark] : marks_) {
            if (IPlayer* player = tasks_.core.getPlayers().get(id)) refresh(*player, mark.place);
        }
    }

    void onPlayerEnterCheckpoint(IPlayer& player) override {
        const auto it = marks_.find(player.getID());
        if (it == marks_.end()) return;
        const Mark mark = it->second;
        clear(player);
        hud_.notice(player, "Has llegado: " + mark.place.name);
        if (mark.onArrive) mark.onArrive(player);
    }

    bool onPlayerCommandText(IPlayer& player, StringView message) override {
        if (std::string_view(message.data(), message.size()) != "/gps") return false;
        if (tasks_.inWorld(player.getID())) choose(player);
        return true;
    }

private:
    static constexpr float kRadius = 3.0f;

    struct Mark {
        Place place;
        Arrival onArrive;
    };

    void choose(IPlayer& player) {
        const std::vector<Place> places = this->places();
        std::vector<std::string> rows;
        for (const auto& place : places) rows.push_back(place.name);
        dialogs_.list(player, "GPS", rows,
                      [this, places](IPlayer& p, rp::core::SessionTicket,
                                                         const DialogReply& reply) {
                          if (reply.item < 0 || static_cast<std::size_t>(reply.item) >= places.size()) return;
                          guideTo(p, places[reply.item]);
                          PlayerTasks::say(p, "Marcado en el radar: " + places[reply.item].name + ".");
                      });
    }

    void refresh(IPlayer& player, const Place& place) {
        const Vector3 d = player.getPosition() - place.position;
        const int metres = static_cast<int>(std::sqrt(d.x * d.x + d.y * d.y));
        hud_.guide(player, player.getInterior() ? std::string()
                                                : place.name + ": " + std::to_string(metres) + " m");
    }

    PlayerTasks& tasks_;
    ICheckpointsComponent*& component_;
    Dialogs& dialogs_;
    Hud& hud_;
    Interaction& interaction_;
    std::vector<Source> sources_;
    std::unordered_map<int, Mark> marks_;
    TimePoint lastRefresh_{};
};

}  // namespace rp::features
