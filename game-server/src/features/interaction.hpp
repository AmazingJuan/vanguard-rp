#pragma once

#include <sdk.hpp>

#include <chrono>
#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/session_registry.hpp"
#include "domain/interaction_rank.hpp"
#include "features/feature.hpp"
#include "features/proximity.hpp"

namespace rp::core {
class PlayerSession;
}

namespace rp::features {

class Dialogs;
class PlayerTasks;

/// One thing that can be done right now. It must check again that it still can
/// when chosen: a window may have been open for a while.
struct Option {
    std::string label;
    std::function<void(IPlayer&, rp::core::SessionTicket)> run;
    /// What F can do here (primary), what the N window lists under "Aquí" (secondary),
    /// or one of its buttons, offered everywhere (general).
    rp::domain::Role role = rp::domain::Role::Secondary;
    /// Among primary options, lower wins (rp::domain::priority).
    int priority = 0;
    /// How far the thing is, when that is at hand; breaks ties between equal priorities and
    /// is compared with the nearest vehicle.
    float distance = -1.0f;
};

/// The only interaction key: F, on foot. A press runs, at once, the best primary option of the
/// place (rp::domain::actionFor), and the line on screen says that same option. Each feature adds
/// what it knows about; the rest of what a place offers goes to the N window.
class Interaction final : public Feature, public PlayerChangeEventHandler {
public:
    using Provider = std::function<void(IPlayer&, rp::core::SessionTicket, std::vector<Option>&)>;
    /// What can be done with one person next to you: the rows of their small menu.
    using PersonProvider = std::function<void(IPlayer&, const Neighbour&, std::vector<Option>&)>;

    Interaction(PlayerTasks& tasks, Dialogs& dialogs) : tasks_(tasks), dialogs_(dialogs) {}

    /// Options appear in the order their providers were added.
    void add(Provider provider) { providers_.push_back(std::move(provider)); }

    void addPerson(PersonProvider provider) { people_.push_back(std::move(provider)); }

    /// For what should always come first.
    void addFirst(Provider provider) { providers_.insert(providers_.begin(), std::move(provider)); }

    /// How far the nearest vehicle someone could get into is, or negative when none is at hand.
    void vehicleDistance(std::function<float(IPlayer&)> distance) { vehicle_ = std::move(distance); }

    /// Told whenever F acted: what is on screen about it must be looked at again.
    void onAction(std::function<void(IPlayer&)> listener) { acted_ = std::move(listener); }

    /// What the providers offer right now, in their order, and then the person beside you.
    std::vector<Option> optionsFor(IPlayer& player, rp::core::SessionTicket ticket) const;

    /// Only the options of one role: the buttons of the N window, or its "Aquí" section.
    std::vector<Option> ofRole(IPlayer& player, rp::core::SessionTicket ticket, rp::domain::Role role) const;

    /// What F does here, if anything. The line on screen and the key both ask this.
    std::optional<Option> actionFor(IPlayer& player, rp::core::SessionTicket ticket) const;
    void attach() override;
    void detach() override;

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { lastPress_.erase(player.getID()); }

    void onPlayerKeyStateChange(IPlayer& player, uint32_t newKeys, uint32_t oldKeys) override;

private:
    using Clock = TimePoint::clock;

    struct Person {
        Neighbour who;
        float distance;
    };

    static std::int64_t millis(Clock::duration d);
    static std::vector<rp::domain::Candidate> candidatesOf(const std::vector<Option>& options);
    std::optional<Person> nearestPerson(IPlayer& player) const;

    /// F beside someone: a small menu with what can be done with them.
    Option personOption(const Person& person) const;
    void openPerson(IPlayer& player, const Neighbour& other) const;

    PlayerTasks& tasks_;
    Dialogs& dialogs_;
    std::vector<Provider> providers_;
    std::vector<PersonProvider> people_;
    std::function<float(IPlayer&)> vehicle_;
    std::function<void(IPlayer&)> acted_;
    std::unordered_map<int, TimePoint> lastPress_;
};

}  // namespace rp::features
