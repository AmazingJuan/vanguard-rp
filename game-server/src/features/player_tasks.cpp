#include "features/player_tasks.hpp"

#include "core/player_session.hpp"

namespace rp::features {

PlayerTasks::PlayerTasks(ICore& core, rp::core::SessionRegistry& sessions, rp::core::AsyncDispatcher& io)
    : core(core), sessions(sessions), io(io) {}

void PlayerTasks::say(IPlayer& player, const std::string& utf8,
                      std::uint32_t colour) {
    auto text = rp::domain::utf8ToClient(utf8);
    if (text.size() > kClientLineLimit) text.resize(kClientLineLimit);
    player.sendClientMessage(Colour::FromRGBA(colour), StringView(text.data(), text.size()));
}

void PlayerTasks::forget(int playerId) {
    watched_.erase(playerId);
    calls_.erase(playerId);
}

void PlayerTasks::tell(const std::vector<std::string>& accountIds, const std::string& utf8,
                       std::uint32_t colour) {
    sessions.forEach([&](rp::core::SessionTicket ticket, rp::core::PlayerSession& s) {
        for (const auto& id : accountIds) {
            if (s.accountId() != id) continue;
            if (IPlayer* p = core.getPlayers().get(ticket.playerId)) say(*p, utf8, colour);
        }
    });
}

std::optional<rp::core::SessionTicket> PlayerTasks::inWorld(int playerId) {
    std::optional<rp::core::SessionTicket> found;
    sessions.forEach([&](rp::core::SessionTicket ticket, rp::core::PlayerSession& s) {
        if (ticket.playerId == playerId && s.state() == rp::core::SessionState::InGame) {
            found = ticket;
        }
    });
    return found;
}

void PlayerTasks::kickSoon(rp::core::SessionTicket ticket, const char* reason) {
    core.printLn("[rp] kick (%d): %s", ticket.playerId, reason);
    kicks_.push_back({ticket, Time::now() + std::chrono::milliseconds(500)});
}

void PlayerTasks::onTick(TimePoint now) {
    for (std::size_t i = 0; i < kicks_.size();) {
        if (now < kicks_[i].second) {
            ++i;
            continue;
        }
        const auto ticket = kicks_[i].first;
        kicks_.erase(kicks_.begin() + i);
        if (!sessions.find(ticket)) continue;
        if (IPlayer* player = core.getPlayers().get(ticket.playerId)) player->kick();
    }
}

}  // namespace rp::features
