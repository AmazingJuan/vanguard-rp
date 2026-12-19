#pragma once

#include <sdk.hpp>

#include <chrono>
#include <string>

#include "domain/money_command.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"
#include "infrastructure/economy_gateway.hpp"

namespace rp::features {

/// Money commands. The amount on screen is only a copy of the backend's balance.
class Money final : public Feature, public PlayerTextEventHandler {
public:
    Money(PlayerTasks& tasks, rp::infrastructure::EconomyGateway& economy)
        : tasks_(tasks), economy_(economy) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
    }

    bool onPlayerCommandText(IPlayer& player, StringView message) override {
        const auto command = rp::domain::parseMoneyCommand({message.data(), message.size()});
        if (!command) return false;
        const auto actor = tasks_.inWorld(player.getID());
        if (!actor) return true;

        if (command->action == rp::domain::MoneyAction::Balance) showBalance(*actor);
        else transfer(player, *actor, *command);
        return true;
    }

private:
    static constexpr float kReach = 5.0f;

    rp::domain::Credentials credentials(rp::core::SessionTicket ticket) {
        const auto* s = tasks_.sessions.find(ticket);
        return {s->accountId(), s->sessionToken()};
    }

    static void show(IPlayer& player, long long cash) {
        player.resetMoney();
        player.giveMoney(static_cast<int>(cash));
    }

    void showBalance(rp::core::SessionTicket actor) {
        tasks_.run(
            actor,
            [this, who = credentials(actor), id = tasks_.sessions.find(actor)->characterId()] {
                return economy_.balance(who, id);
            },
            [](IPlayer& p, rp::core::SessionTicket, rp::economy::BalanceResponse balance) {
                show(p, balance.cash());
                PlayerTasks::say(p, "Efectivo: $" + std::to_string(balance.cash()) +
                                        " | Banco: $" + std::to_string(balance.bank_balance()));
            });
    }

    void transfer(IPlayer& player, rp::core::SessionTicket actor,
                  const rp::domain::MoneyCommand& command) {
        const auto target =
            command.targetId < 0 ? std::nullopt : tasks_.inWorld(command.targetId);
        IPlayer* other = target ? tasks_.core.getPlayers().get(command.targetId) : nullptr;
        if (!other) {
            PlayerTasks::say(player, "Uso: /pagar id cantidad");
            return;
        }
        // Handing over cash takes being there; that is a matter of the game world.
        if (command.action == rp::domain::MoneyAction::Pay && !within(player, *other)) {
            PlayerTasks::say(player, "Tienes que estar al lado de esa persona.");
            return;
        }

        const std::string key = std::to_string(startedAt_) + "-" + std::to_string(++operations_);
        tasks_.run(
            actor,
            [this, action = command.action, who = credentials(actor),
             from = tasks_.sessions.find(actor)->characterId(),
             to = tasks_.sessions.find(*target)->characterId(), amount = command.amount, key] {
                return economy_.transfer(action, who, from, to, amount, key);
            },
            [this, other = *target, amount = command.amount](
                IPlayer& p, rp::core::SessionTicket, rp::economy::TransferResponse result) {
                if (result.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::say(p, result.message() + ".");
                    return;
                }
                show(p, result.cash());
                PlayerTasks::say(p, "Entregaste $" + std::to_string(amount) + ".");
                IPlayer* receiver = tasks_.core.getPlayers().get(other.playerId);
                if (receiver && tasks_.sessions.find(other)) {
                    show(*receiver, result.target_cash());
                    PlayerTasks::say(*receiver, "Recibiste $" + std::to_string(amount) + ".");
                }
            });
    }

    static bool within(IPlayer& a, IPlayer& b) {
        const Vector3 d = a.getPosition() - b.getPosition();
        return a.getInterior() == b.getInterior() && a.getVirtualWorld() == b.getVirtualWorld() &&
               d.x * d.x + d.y * d.y + d.z * d.z <= kReach * kReach;
    }

    PlayerTasks& tasks_;
    rp::infrastructure::EconomyGateway& economy_;
    // Makes operation keys unique across restarts of the game server.
    const long long startedAt_ = std::chrono::duration_cast<std::chrono::milliseconds>(
                                     std::chrono::system_clock::now().time_since_epoch()).count();
    unsigned long long operations_ = 0;
};

}  // namespace rp::features
