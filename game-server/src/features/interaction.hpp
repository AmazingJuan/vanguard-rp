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

#include "domain/interaction_rank.hpp"
#include "features/dialogs.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"
#include "features/proximity.hpp"

namespace rp::features {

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
    std::vector<Option> optionsFor(IPlayer& player, rp::core::SessionTicket ticket) const {
        std::vector<Option> options;
        for (const auto& provider : providers_) provider(player, ticket, options);
        if (const auto person = nearestPerson(player)) options.push_back(personOption(*person));
        return options;
    }

    /// Only the options of one role: the buttons of the N window, or its "Aquí" section.
    std::vector<Option> ofRole(IPlayer& player, rp::core::SessionTicket ticket, rp::domain::Role role) const {
        std::vector<Option> options;
        for (const auto& provider : providers_) provider(player, ticket, options);
        std::erase_if(options, [role](const Option& o) { return o.role != role; });
        return options;
    }

    /// What F does here, if anything. The line on screen and the key both ask this.
    std::optional<Option> actionFor(IPlayer& player, rp::core::SessionTicket ticket) const {
        auto options = optionsFor(player, ticket);
        const auto candidates = candidatesOf(options);
        const bool any = rp::domain::primaryOf(candidates).has_value();
        const float vehicle = any && vehicle_ ? vehicle_(player) : -1.0f;
        const auto chosen = rp::domain::actionFor(candidates, vehicle);
        if (!chosen) return std::nullopt;
        return std::move(options[*chosen]);
    }

    void attach() override {
        tasks_.core.getPlayers().getPlayerChangeDispatcher().addEventHandler(this);
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerChangeDispatcher().removeEventHandler(this);
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { lastPress_.erase(player.getID()); }

    void onPlayerKeyStateChange(IPlayer& player, uint32_t newKeys, uint32_t oldKeys) override {
        if (!(newKeys & Key::SECONDARY_ATTACK) || (oldKeys & Key::SECONDARY_ATTACK)) return;
        if (player.getState() != PlayerState_OnFoot || dialogs_.isOpen(player)) return;
        const int id = player.getID();
        const auto now = Clock::now();
        if (const auto last = lastPress_.find(id);
            last != lastPress_.end() && rp::domain::tapIsRepeat(millis(now - last->second))) {
            return;
        }
        const auto ticket = tasks_.inWorld(id);
        if (!ticket) return;
        const auto action = actionFor(player, *ticket);
        if (!action) return;
        lastPress_.insert_or_assign(id, now);
        action->run(player, *ticket);
        if (acted_) acted_(player);
    }

private:
    using Clock = TimePoint::clock;

    struct Person {
        Neighbour who;
        float distance;
    };

    static std::int64_t millis(Clock::duration d) {
        return std::chrono::duration_cast<std::chrono::milliseconds>(d).count();
    }

    static std::vector<rp::domain::Candidate> candidatesOf(const std::vector<Option>& options) {
        std::vector<rp::domain::Candidate> candidates;
        candidates.reserve(options.size());
        for (const auto& o : options) candidates.push_back({o.role, o.priority, o.distance});
        return candidates;
    }

    std::optional<Person> nearestPerson(IPlayer& player) const {
        if (people_.empty()) return std::nullopt;
        std::optional<Person> best;
        for (const auto& other : neighbours(tasks_, player)) {
            IPlayer* them = tasks_.core.getPlayers().get(other.ticket.playerId);
            if (!them) continue;
            const Vector3 d = them->getPosition() - player.getPosition();
            const float distance = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
            if (!best || distance < best->distance) best = Person{other, distance};
        }
        return best;
    }

    /// F beside someone: a small menu with what can be done with them.
    Option personOption(const Person& person) const {
        const Neighbour other = person.who;
        return {"Interactuar con " + other.name,
                [this, other](IPlayer& p, rp::core::SessionTicket) { openPerson(p, other); },
                rp::domain::Role::Primary, rp::domain::priority::kPerson, person.distance};
    }

    void openPerson(IPlayer& player, const Neighbour& other) const {
        IPlayer* them = tasks_.sessions.find(other.ticket) ? tasks_.core.getPlayers().get(other.ticket.playerId)
                                                           : nullptr;
        if (!them || !nextTo(player, *them)) {
            PlayerTasks::say(player, other.name + " ya no está a tu lado.");
            return;
        }
        std::vector<Option> options;
        for (const auto& provider : people_) provider(player, other, options);
        if (options.empty()) return;
        std::vector<std::string> rows;
        for (const auto& o : options) rows.push_back(o.label);
        dialogs_.list(player, other.name, rows,
                      [options = std::move(options)](IPlayer& p, rp::core::SessionTicket t, const DialogReply& reply) {
                          if (reply.item >= 0 && static_cast<std::size_t>(reply.item) < options.size()) {
                              options[reply.item].run(p, t);
                          }
                      });
    }

    PlayerTasks& tasks_;
    Dialogs& dialogs_;
    std::vector<Provider> providers_;
    std::vector<PersonProvider> people_;
    std::function<float(IPlayer&)> vehicle_;
    std::function<void(IPlayer&)> acted_;
    std::unordered_map<int, TimePoint> lastPress_;
};

}  // namespace rp::features
