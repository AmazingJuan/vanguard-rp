#pragma once

#include <sdk.hpp>

#include <chrono>
#include <string>
#include <unordered_map>

#include "features/feature.hpp"
#include "features/player_tasks.hpp"
#include "infrastructure/economy_gateway.hpp"

namespace rp::features {

/// Dying costs money. The client also changes its own money on death, so the
/// real balance is shown again once the person is back on their feet.
class Medical final : public Feature, public PlayerDamageEventHandler, public PlayerSpawnEventHandler {
public:
    Medical(PlayerTasks& tasks, rp::infrastructure::EconomyGateway& economy) : tasks_(tasks), economy_(economy) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerDamageDispatcher().addEventHandler(this);
        tasks_.core.getPlayers().getPlayerSpawnDispatcher().addEventHandler(this);
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerDamageDispatcher().removeEventHandler(this);
        tasks_.core.getPlayers().getPlayerSpawnDispatcher().removeEventHandler(this);
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { bills_.erase(player.getID()); }

    void onPlayerDeath(IPlayer& player, IPlayer*, int) override {
        const auto ticket = tasks_.inWorld(player.getID());
        if (!ticket) return;
        const auto* session = tasks_.sessions.find(*ticket);
        const std::string key = "death-" + std::to_string(startedAt_) + "-" + std::to_string(++deaths_);
        tasks_.run(*ticket,
            [this, who = rp::domain::Credentials{session->accountId(), session->sessionToken()},
             character = session->characterId(), key] { return economy_.chargeDeath(who, character, key); },
            [this](IPlayer& p, rp::core::SessionTicket, rp::economy::DeathResponse bill) {
                bills_[p.getID()] = {bill.charged(), bill.cash()};
                show(p);
            });
    }

    void onPlayerSpawn(IPlayer& player) override {
        const auto it = bills_.find(player.getID());
        if (it == bills_.end()) return;
        show(player);
        if (it->second.charged > 0) {
            PlayerTasks::say(player, "El hospital te cobró $" + std::to_string(it->second.charged) + ".");
        }
        bills_.erase(it);
    }

private:
    struct Bill {
        long long charged;
        long long cash;
    };

    void show(IPlayer& player) {
        player.resetMoney();
        player.giveMoney(static_cast<int>(bills_[player.getID()].cash));
    }

    PlayerTasks& tasks_;
    rp::infrastructure::EconomyGateway& economy_;
    std::unordered_map<int, Bill> bills_;
    const long long startedAt_ = std::chrono::duration_cast<std::chrono::milliseconds>(
                                     std::chrono::system_clock::now().time_since_epoch()).count();
    unsigned long long deaths_ = 0;
};

}  // namespace rp::features
