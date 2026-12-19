#pragma once

#include <sdk.hpp>

#include <chrono>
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
/// when chosen: the menu may have been open for a while.
struct Option {
    std::string label;
    std::function<void(IPlayer&, rp::core::SessionTicket)> run;
    /// Whether a tap can run it, it is only of this place, or it is offered everywhere.
    rp::domain::Role role = rp::domain::Role::Secondary;
    /// Among primary options, lower wins (rp::domain::priority).
    int priority = 0;
    /// How far the thing is, when that is at hand; breaks ties between equal priorities.
    float distance = -1.0f;
};

/// The Y key. A tap runs the primary option of the place at once (going through a door,
/// talking, picking up, the line at the pier, your own vehicle); aiming at a person and tapping
/// opens a menu for them; holding it opens the list with everything. Each feature adds what it knows about.
class Interaction final : public Feature, public PlayerChangeEventHandler {
public:
    using Provider = std::function<void(IPlayer&, rp::core::SessionTicket, std::vector<Option>&)>;
    /// What can be done with one person next to you. Shown in the list for each of them,
    /// and alone in the menu of the one you aim at.
    using PersonProvider = std::function<void(IPlayer&, const Neighbour&, std::vector<Option>&)>;

    Interaction(PlayerTasks& tasks, Dialogs& dialogs) : tasks_(tasks), dialogs_(dialogs) {}

    /// Options appear in the order their providers were added.
    void add(Provider provider) { providers_.push_back(std::move(provider)); }

    void addPerson(PersonProvider provider) { people_.push_back(std::move(provider)); }

    /// For what should always come first.
    void addFirst(Provider provider) { providers_.insert(providers_.begin(), std::move(provider)); }

    /// What can be done right now, in the order the providers gave it.
    std::vector<Option> optionsFor(IPlayer& player, rp::core::SessionTicket ticket) const {
        std::vector<Option> options;
        for (const auto& provider : providers_) provider(player, ticket, options);
        if (!people_.empty()) {
            for (const auto& other : neighbours(tasks_, player)) {
                for (const auto& provider : people_) provider(player, other, options);
            }
        }
        return options;
    }

    /// What a tap would do here, and whether the list holds more of this place.
    struct Tap {
        std::string label;  // empty when a tap does nothing
        bool more = false;
    };

    Tap tapFor(IPlayer& player, rp::core::SessionTicket ticket) const {
        const auto options = optionsFor(player, ticket);
        const auto candidates = candidatesOf(options);
        const auto primary = rp::domain::primaryOf(candidates);
        if (!primary) return {};
        return {options[*primary].label, rp::domain::hasMoreHere(candidates)};
    }

    void attach() override {
        tasks_.core.getPlayers().getPlayerChangeDispatcher().addEventHandler(this);
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerChangeDispatcher().removeEventHandler(this);
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override {
        pressed_.erase(player.getID());
        lastTap_.erase(player.getID());
    }

    /// Y held long enough opens the list while it is still down.
    void onTick(TimePoint) override {
        const auto now = Clock::now();
        for (auto it = pressed_.begin(); it != pressed_.end();) {
            IPlayer* player = tasks_.core.getPlayers().get(it->first);
            if (!player || player->getState() != PlayerState_OnFoot) {
                it = pressed_.erase(it);  // died, got in a vehicle or left: forget the press
                continue;
            }
            if (!it->second.listed &&
                rp::domain::pressStep(millis(now - it->second.at), false, false) == rp::domain::PressStep::OpenList) {
                it->second.listed = true;
                openList(*player);
            }
            ++it;
        }
    }

    void onPlayerKeyStateChange(IPlayer& player, uint32_t newKeys, uint32_t oldKeys) override {
        const int id = player.getID();
        const bool down = newKeys & Key::YES, was = oldKeys & Key::YES;
        if (down && !was) {
            if (player.getState() != PlayerState_OnFoot || dialogs_.isOpen(player)) {
                pressed_.erase(id);  // a window is up: this press is not for the world
                return;
            }
            pressed_.insert_or_assign(id, Press{Clock::now(), false});
        } else if (!down && was) {
            const auto it = pressed_.find(id);
            if (it == pressed_.end()) return;
            const Press press = it->second;
            pressed_.erase(it);
            if (player.getState() != PlayerState_OnFoot) return;
            switch (rp::domain::pressStep(millis(Clock::now() - press.at), true, press.listed)) {
                case rp::domain::PressStep::RunPrimary: tap(player); break;
                case rp::domain::PressStep::OpenList: openList(player); break;
                default: break;
            }
        }
    }

private:
    using Clock = TimePoint::clock;

    struct Press {
        TimePoint at;
        bool listed;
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

    void tap(IPlayer& player) {
        const int id = player.getID();
        const auto now = Clock::now();
        if (const auto last = lastTap_.find(id); last != lastTap_.end() && rp::domain::tapIsRepeat(millis(now - last->second))) {
            return;
        }
        if (dialogs_.isOpen(player)) return;
        const auto ticket = tasks_.inWorld(id);
        if (!ticket) return;
        if (aimedMenu(player)) {
            lastTap_.insert_or_assign(id, now);
            return;
        }
        const auto options = optionsFor(player, *ticket);
        const auto primary = rp::domain::primaryOf(candidatesOf(options));
        if (!primary) {
            PlayerTasks::say(player, "Mantén Y para ver más opciones.");
            return;
        }
        lastTap_.insert_or_assign(id, now);
        options[*primary].run(player, *ticket);
    }

    /// Aiming at someone next to you: their menu. Aiming needs a weapon in some clients, so the
    /// same options are in the list too.
    bool aimedMenu(IPlayer& player) {
        if (people_.empty()) return false;
        IPlayer* target = player.getTargetPlayer();
        if (!target || target == &player || !nextTo(player, *target)) return false;
        const auto theirs = tasks_.inWorld(target->getID());
        if (!theirs) return false;
        const StringView name = target->getName();
        const Neighbour other{*theirs, std::string(name.data(), name.size())};
        std::vector<Option> options;
        for (const auto& provider : people_) provider(player, other, options);
        if (options.empty()) return false;
        std::vector<std::string> rows;
        for (const auto& o : options) rows.push_back(o.label);
        dialogs_.list(player, other.name, rows,
                      [options = std::move(options)](IPlayer& p, rp::core::SessionTicket t, const DialogReply& reply) {
                          if (reply.item >= 0 && static_cast<std::size_t>(reply.item) < options.size()) {
                              options[reply.item].run(p, t);
                          }
                      });
        return true;
    }

    void openList(IPlayer& player) {
        if (dialogs_.isOpen(player)) return;
        const auto ticket = tasks_.inWorld(player.getID());
        if (!ticket) return;
        const std::vector<Option> found = optionsFor(player, *ticket);
        std::vector<Option> options;
        std::vector<std::string> rows;
        for (const std::size_t i : rp::domain::listOrder(candidatesOf(found))) {
            options.push_back(found[i]);
            rows.push_back(found[i].label);
        }
        if (options.empty()) {
            PlayerTasks::fail(player, "Aquí no hay nada que hacer.");
            return;
        }
        dialogs_.list(player, "Interactuar", rows,
                      [options = std::move(options)](IPlayer& p, rp::core::SessionTicket t,
                                                     const DialogReply& reply) {
                          if (reply.item >= 0 && static_cast<std::size_t>(reply.item) < options.size()) {
                              options[reply.item].run(p, t);
                          }
                      });
    }

    PlayerTasks& tasks_;
    Dialogs& dialogs_;
    std::vector<Provider> providers_;
    std::vector<PersonProvider> people_;
    std::unordered_map<int, Press> pressed_;
    std::unordered_map<int, TimePoint> lastTap_;
};

}  // namespace rp::features
