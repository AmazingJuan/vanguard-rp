#pragma once

#include <sdk.hpp>

#include <chrono>
#include <string>

#include "core/session_registry.hpp"
#include "domain/character.hpp"
#include "domain/layout.hpp"
#include "domain/money_command.hpp"
#include "domain/theme.hpp"
#include "features/feature.hpp"

namespace rp::infrastructure {
class EconomyGateway;
}

namespace rp::features {

class Dialogs;
class Interaction;
class Neighbour;
class PersonalWindow;
class PlayerTasks;

/// Money commands. The amount on screen is only a copy of the backend's balance.
class Money final : public Feature, public PlayerTextEventHandler {
public:
    Money(PlayerTasks& tasks, rp::infrastructure::EconomyGateway& economy, Interaction& interaction,
          Dialogs& dialogs, PersonalWindow& personal);
    void attach() override;
    void detach() override;
    bool onPlayerCommandText(IPlayer& player, StringView message) override;
private:
    rp::domain::Credentials credentials(rp::core::SessionTicket ticket);
    static void show(IPlayer& player, long long cash);

    /// The section: what you carry and have in the bank, and a row for each person next to you.
    void showSection(rp::core::SessionTicket actor);
    void askAmount(IPlayer& player, const Neighbour& other);
    void transferCommand(IPlayer& player, rp::core::SessionTicket actor,
                         const rp::domain::MoneyCommand& command);
    void transfer(IPlayer& player, rp::core::SessionTicket actor, rp::core::SessionTicket target,
                  rp::domain::MoneyAction action, long long amount);

    PlayerTasks& tasks_;
    rp::infrastructure::EconomyGateway& economy_;
    Interaction& interaction_;
    Dialogs& dialogs_;
    PersonalWindow& personal_;
    // Makes operation keys unique across restarts of the game server.
    const long long startedAt_ = std::chrono::duration_cast<std::chrono::milliseconds>(
                                     std::chrono::system_clock::now().time_since_epoch()).count();
    unsigned long long operations_ = 0;
};

}  // namespace rp::features
