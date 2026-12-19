#pragma once

#include <sdk.hpp>

#include <chrono>
#include <string>

#include "domain/money_command.hpp"
#include "features/dialogs.hpp"
#include "features/feature.hpp"
#include "features/interaction.hpp"
#include "features/player_tasks.hpp"
#include "features/proximity.hpp"
#include "infrastructure/economy_gateway.hpp"

namespace rp::features {

/// Money commands. The amount on screen is only a copy of the backend's balance.
class Money final : public Feature, public PlayerTextEventHandler {
public:
    Money(PlayerTasks& tasks, rp::infrastructure::EconomyGateway& economy, Interaction& interaction,
          Dialogs& dialogs)
        : tasks_(tasks), economy_(economy), interaction_(interaction), dialogs_(dialogs) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
        interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
            for (const auto& other : neighbours(tasks_, player)) {
                options.push_back({"Dar dinero a " + other.name,
                                   [this, other](IPlayer& p, rp::core::SessionTicket) {
                                       askAmount(p, other);
                                   }});
            }
            options.push_back({"Ver mi dinero", [this](IPlayer&, rp::core::SessionTicket t) {
                                   showBalance(t);
                               }, rp::domain::Role::General});
        });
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
        else transferCommand(player, *actor, *command);
        return true;
    }

private:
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

    void askAmount(IPlayer& player, const Neighbour& other) {
        dialogs_.input(player, "Dar dinero", "¿Cuánto efectivo le das a " + other.name + "?",
                       [this, other](IPlayer& p, rp::core::SessionTicket t, const DialogReply& reply) {
                           const auto amount = rp::domain::parseAmount(reply.text);
                           if (!amount) {
                               PlayerTasks::fail(p, "Escribe una cantidad en números.");
                               return;
                           }
                           transfer(p, t, other.ticket, rp::domain::MoneyAction::Pay, *amount);
                       });
    }

    void transferCommand(IPlayer& player, rp::core::SessionTicket actor,
                         const rp::domain::MoneyCommand& command) {
        const auto target =
            command.targetId < 0 ? std::nullopt : tasks_.inWorld(command.targetId);
        if (!target) {
            PlayerTasks::say(player, "Uso: /pagar id cantidad");
            return;
        }
        transfer(player, actor, *target, command.action, command.amount);
    }

    void transfer(IPlayer& player, rp::core::SessionTicket actor, rp::core::SessionTicket target,
                  rp::domain::MoneyAction action, long long amount) {
        IPlayer* other = tasks_.sessions.find(target)
                             ? tasks_.core.getPlayers().get(target.playerId)
                             : nullptr;
        if (!other) {
            PlayerTasks::fail(player, "Esa persona ya se desconectó.");
            return;
        }
        // Handing over cash takes being there; that is a matter of the game world.
        if (action == rp::domain::MoneyAction::Pay && !nextTo(player, *other)) {
            PlayerTasks::fail(player, "Tienes que estar al lado de esa persona.");
            return;
        }

        const std::string key = std::to_string(startedAt_) + "-" + std::to_string(++operations_);
        tasks_.run(
            actor,
            [this, action, who = credentials(actor),
             from = tasks_.sessions.find(actor)->characterId(),
             to = tasks_.sessions.find(target)->characterId(), amount, key] {
                return economy_.transfer(action, who, from, to, amount, key);
            },
            [this, other = target, amount](
                IPlayer& p, rp::core::SessionTicket, rp::economy::TransferResponse result) {
                if (result.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::fail(p, result.message() + ".");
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

    PlayerTasks& tasks_;
    rp::infrastructure::EconomyGateway& economy_;
    Interaction& interaction_;
    Dialogs& dialogs_;
    // Makes operation keys unique across restarts of the game server.
    const long long startedAt_ = std::chrono::duration_cast<std::chrono::milliseconds>(
                                     std::chrono::system_clock::now().time_since_epoch()).count();
    unsigned long long operations_ = 0;
};

}  // namespace rp::features
