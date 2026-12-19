#include "features/medical.hpp"

#include "core/player_session.hpp"
#include "core/session_registry.hpp"
#include "domain/character.hpp"
#include "economy/economy.pb.h"
#include "features/player_tasks.hpp"
#include "infrastructure/economy_gateway.hpp"

namespace rp::features {

void Medical::attach() {
    tasks_.core.getPlayers().getPlayerDamageDispatcher().addEventHandler(this);
    tasks_.core.getPlayers().getPlayerSpawnDispatcher().addEventHandler(this);
}

void Medical::detach() {
    tasks_.core.getPlayers().getPlayerDamageDispatcher().removeEventHandler(this);
    tasks_.core.getPlayers().getPlayerSpawnDispatcher().removeEventHandler(this);
}

void Medical::onPlayerDeath(IPlayer& player, IPlayer*, int) {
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

void Medical::onPlayerSpawn(IPlayer& player) {
    const auto it = bills_.find(player.getID());
    if (it == bills_.end()) return;
    show(player);
    if (it->second.charged > 0) {
        PlayerTasks::say(player, "El hospital te cobró $" + std::to_string(it->second.charged) + ".");
    }
    bills_.erase(it);
}

void Medical::show(IPlayer& player) {
    player.resetMoney();
    player.giveMoney(static_cast<int>(bills_[player.getID()].cash));
}

}  // namespace rp::features
