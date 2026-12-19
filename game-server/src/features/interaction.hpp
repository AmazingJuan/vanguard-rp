#pragma once

#include <sdk.hpp>

#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "features/dialogs.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

/// One thing that can be done right now. It must check again that it still can
/// when chosen: the menu may have been open for a while.
struct Option {
    std::string label;
    std::function<void(IPlayer&, rp::core::SessionTicket)> run;
    /// Offered everywhere (GPS, help, money...), so it says nothing about where you are.
    bool general = false;
};

/// The Y key: what can be done here. Each feature adds what it knows about.
class Interaction final : public Feature, public PlayerChangeEventHandler {
public:
    using Provider = std::function<void(IPlayer&, rp::core::SessionTicket, std::vector<Option>&)>;

    Interaction(PlayerTasks& tasks, Dialogs& dialogs) : tasks_(tasks), dialogs_(dialogs) {}

    /// Options appear in the order their providers were added.
    void add(Provider provider) { providers_.push_back(std::move(provider)); }

    /// For what should always come first.
    void addFirst(Provider provider) { providers_.insert(providers_.begin(), std::move(provider)); }

    /// What can be done right now, in the order the menu shows it.
    std::vector<Option> optionsFor(IPlayer& player, rp::core::SessionTicket ticket) const {
        std::vector<Option> options;
        for (const auto& provider : providers_) provider(player, ticket, options);
        return options;
    }

    void attach() override {
        tasks_.core.getPlayers().getPlayerChangeDispatcher().addEventHandler(this);
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerChangeDispatcher().removeEventHandler(this);
    }

    void onPlayerKeyStateChange(IPlayer& player, uint32_t newKeys, uint32_t oldKeys) override {
        const bool pressed = (newKeys & Key::YES) && !(oldKeys & Key::YES);
        if (!pressed || player.getState() != PlayerState_OnFoot) return;
        open(player);
    }

private:
    void open(IPlayer& player) {
        const auto ticket = tasks_.inWorld(player.getID());
        if (!ticket) return;
        std::vector<Option> options = optionsFor(player, *ticket);
        if (options.empty()) {
            PlayerTasks::fail(player, "Aquí no hay nada que hacer.");
            return;
        }
        std::vector<std::string> rows;
        for (const auto& option : options) rows.push_back(option.label);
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
};

}  // namespace rp::features
