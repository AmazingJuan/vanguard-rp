#pragma once

#include <sdk.hpp>

#include <chrono>
#include <optional>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/async_dispatcher.hpp"
#include "core/session_registry.hpp"
#include "domain/anticheat.hpp"
#include "domain/text_encoding.hpp"
#include "domain/theme.hpp"

namespace rp::features {

/// What every feature needs to talk to a player and to the backend on their behalf.
class PlayerTasks {
public:
    PlayerTasks(ICore& core, rp::core::SessionRegistry& sessions, rp::core::AsyncDispatcher& io)
        : core(core), sessions(sessions), io(io) {}

    ICore& core;
    rp::core::SessionRegistry& sessions;
    rp::core::AsyncDispatcher& io;

    static void say(IPlayer& player, const std::string& utf8,
                    std::uint32_t colour = rp::domain::theme::kText) {
        auto text = rp::domain::utf8ToClient(utf8);
        if (text.size() > kClientLineLimit) text.resize(kClientLineLimit);
        player.sendClientMessage(Colour::FromRGBA(colour), StringView(text.data(), text.size()));
    }

    /// Something that could not be done, and why.
    static void fail(IPlayer& player, const std::string& utf8) { say(player, utf8, rp::domain::theme::kDanger); }

    /// What the server has given this connection; features tell it before they move or heal.
    rp::domain::Watch& watch(int playerId) { return watched_[playerId]; }
    void forget(int playerId) {
        watched_.erase(playerId);
        calls_.erase(playerId);
    }

    /// Says something to whoever is connected with one of these accounts.
    void tell(const std::vector<std::string>& accountIds, const std::string& utf8,
              std::uint32_t colour = rp::domain::theme::kGold) {
        sessions.forEach([&](rp::core::SessionTicket ticket, rp::core::PlayerSession& s) {
            for (const auto& id : accountIds) {
                if (s.accountId() != id) continue;
                if (IPlayer* p = core.getPlayers().get(ticket.playerId)) say(*p, utf8, colour);
            }
        });
    }

    /// The connection of a player whose character is standing in the world.
    std::optional<rp::core::SessionTicket> inWorld(int playerId) {
        std::optional<rp::core::SessionTicket> found;
        sessions.forEach([&](rp::core::SessionTicket ticket, rp::core::PlayerSession& s) {
            if (ticket.playerId == playerId && s.state() == rp::core::SessionState::InGame) {
                found = ticket;
            }
        });
        return found;
    }

    /// Backend calls that failed since the last time this was asked.
    int takeErrors() { return std::exchange(errors_, 0); }

    /// Kicks a moment later, so the player can read why. `reason` is for the log.
    void kickSoon(rp::core::SessionTicket ticket, const char* reason) {
        core.printLn("[rp] kick (%d): %s", ticket.playerId, reason);
        kicks_.push_back({ticket, Time::now() + std::chrono::milliseconds(500)});
    }

    void onTick(TimePoint now) {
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

    /// Runs a backend call and resumes only if that same connection is still there.
    /// `orphan` undoes what the call acquired when the player already left.
    template <typename Work, typename Done, typename Orphan = std::nullptr_t>
    void run(rp::core::SessionTicket ticket, Work work, Done done, Orphan orphan = nullptr) {
        using Result = std::invoke_result_t<Work>;
        // Nobody playing asks this often; a script does.
        if (calls_.try_emplace(ticket.playerId, std::chrono::seconds(10)).first->second.add(Time::now()) > 40) {
            if (IPlayer* p = core.getPlayers().get(ticket.playerId)) fail(*p, "Vas muy rápido, espera un momento.");
            return;
        }
        io.dispatch(
            [work = std::move(work)]() mutable {
                std::pair<std::optional<Result>, std::string> out;
                try {
                    out.first = work();
                } catch (const std::exception& e) {
                    out.second = e.what();
                }
                return out;
            },
            [this, ticket, done = std::move(done), orphan = std::move(orphan)](
                std::pair<std::optional<Result>, std::string> out) mutable {
                IPlayer* player = core.getPlayers().get(ticket.playerId);
                if (!player || !sessions.find(ticket)) {
                    if constexpr (!std::is_same_v<Orphan, std::nullptr_t>) {
                        if (out.first) orphan(std::move(*out.first));
                    }
                    return;
                }
                if (!out.first) {
                    core.printLn("[rp] %s", out.second.c_str());
                    ++errors_;
                    say(*player, "El servidor no está disponible. Vuelve a intentarlo en un momento.");
                    kickSoon(ticket, "backend call failed");
                    return;
                }
                done(*player, ticket, std::move(*out.first));
            });
    }

private:
    static constexpr std::size_t kClientLineLimit = 144;

    std::vector<std::pair<rp::core::SessionTicket, TimePoint>> kicks_;
    int errors_ = 0;
    std::unordered_map<int, rp::domain::Watch> watched_;
    std::unordered_map<int, rp::domain::Window> calls_;
};

}  // namespace rp::features
