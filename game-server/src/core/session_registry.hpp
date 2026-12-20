#pragma once

#include <cstdint>
#include <optional>
#include <unordered_map>
#include <utility>

#include "core/player_session.hpp"

namespace rp::core {

/// Identifies one connection. open.mp reuses player ids, so an async reply must
/// carry this ticket instead of the bare id.
struct SessionTicket {
    int playerId;
    std::uint64_t generation;

    bool operator==(const SessionTicket&) const = default;
};

class SessionRegistry {
public:
    SessionTicket connect(int playerId) {
        const SessionTicket ticket{playerId, ++lastGeneration_};
        entries_.insert_or_assign(playerId, Entry{ticket.generation, PlayerSession{playerId}});
        return ticket;
    }

    /// Returns the session that ended, if there was one.
    std::optional<PlayerSession> disconnect(int playerId) {
        auto it = entries_.find(playerId);
        if (it == entries_.end()) return std::nullopt;
        PlayerSession session = std::move(it->second.session);
        entries_.erase(it);
        session.transitionTo(SessionState::Disconnecting);
        return session;
    }

    /// The current session of a connected player, or nullptr.
    const PlayerSession* current(int playerId) const {
        auto it = entries_.find(playerId);
        return it == entries_.end() ? nullptr : &it->second.session;
    }

    /// nullptr when that connection is gone.
    PlayerSession* find(const SessionTicket& ticket) {
        auto it = entries_.find(ticket.playerId);
        if (it == entries_.end() || it->second.generation != ticket.generation) return nullptr;
        return &it->second.session;
    }

    template <typename Fn>
    void forEach(Fn&& fn) {
        for (auto& [playerId, entry] : entries_) {
            fn(SessionTicket{playerId, entry.generation}, entry.session);
        }
    }

private:
    struct Entry {
        std::uint64_t generation;
        PlayerSession session;
    };

    std::uint64_t lastGeneration_{0};
    std::unordered_map<int, Entry> entries_;
};

}  // namespace rp::core
