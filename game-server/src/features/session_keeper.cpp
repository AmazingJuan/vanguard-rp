#include "features/session_keeper.hpp"

#include "core/player_session.hpp"
#include "core/session_registry.hpp"
#include "features/player_tasks.hpp"
#include "infrastructure/account_gateway.hpp"

namespace rp::features {

SessionKeeper::SessionKeeper(PlayerTasks& tasks, rp::infrastructure::AccountGateway& accounts)
    : tasks_(tasks), accounts_(accounts) {}

void SessionKeeper::attach() {
    tasks_.io.dispatch(
        [this] {
            const std::string pong = accounts_.ping();
            return std::make_pair(pong, accounts_.resetSessions());
        },
        [this](std::pair<std::string, int> result) {
            tasks_.core.printLn("[rp] %s; stale sessions released: %d",
                                result.first.c_str(), result.second);
        });
}

void SessionKeeper::onTick(TimePoint now) {
    if (now - lastBeat_ < kEvery) return;
    lastBeat_ = now;

    std::vector<std::pair<std::string, std::string>> active;
    std::vector<std::pair<rp::core::SessionTicket, std::string>> tickets;
    tasks_.sessions.forEach([&](rp::core::SessionTicket ticket, rp::core::PlayerSession& s) {
        if (s.accountId().empty()) return;
        active.emplace_back(s.accountId(), s.sessionToken());
        tickets.emplace_back(ticket, s.accountId());
    });
    if (active.empty()) return;

    tasks_.io.dispatch(
        [this, active = std::move(active)] { return accounts_.heartbeat(active); },
        [this, tickets = std::move(tickets)](std::vector<std::string> lost) {
            for (const auto& accountId : lost) {
                for (const auto& [ticket, owner] : tickets) {
                    if (owner == accountId) tasks_.kickSoon(ticket, "session lost");
                }
            }
        });
}

}  // namespace rp::features
