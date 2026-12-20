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
#include "domain/backend_error.hpp"
#include "domain/text_encoding.hpp"
#include "domain/theme.hpp"

namespace rp::features {

/// What every feature needs to talk to a player and to the backend on their behalf.
class PlayerTasks {
public:
    PlayerTasks(ICore& core, rp::core::SessionRegistry& sessions, rp::core::AsyncDispatcher& io);

    ICore& core;
    rp::core::SessionRegistry& sessions;
    rp::core::AsyncDispatcher& io;

    static void say(IPlayer& player, const std::string& utf8,
                    std::uint32_t colour = rp::domain::theme::kText);

    /// Something that could not be done, and why.
    static void fail(IPlayer& player, const std::string& utf8) { say(player, utf8, rp::domain::theme::kDanger); }

    /// What the server has given this connection; features tell it before they move or heal.
    rp::domain::Watch& watch(int playerId) { return watched_[playerId]; }
    void forget(int playerId);

    /// Says something to whoever is connected with one of these accounts.
    void tell(const std::vector<std::string>& accountIds, const std::string& utf8,
              std::uint32_t colour = rp::domain::theme::kGold);

    /// The connection of a player whose character is standing in the world.
    std::optional<rp::core::SessionTicket> inWorld(int playerId);

    /// Backend calls that failed since the last time this was asked.
    int takeErrors() { return std::exchange(errors_, 0); }

    /// Kicks a moment later, so the player can read why. `reason` is for the log.
    void kickSoon(rp::core::SessionTicket ticket, const char* reason);
    void onTick(TimePoint now);

    /// Runs a backend call and resumes only if that same connection is still there.
    /// `orphan` undoes what the call acquired when the player already left.
    /// `failed` tidies up, or says how to try again, when the call broke and the player stays.
    template <typename Work, typename Done, typename Orphan = std::nullptr_t, typename Failed = std::nullptr_t>
    void run(rp::core::SessionTicket ticket, Work work, Done done, Orphan orphan = nullptr,
             Failed failed = nullptr) {
        using Result = std::invoke_result_t<Work>;
        // Nobody playing asks this often; a script does.
        if (calls_.try_emplace(ticket.playerId, std::chrono::seconds(10)).first->second.add(Time::now()) > 40) {
            if (IPlayer* p = core.getPlayers().get(ticket.playerId)) fail(*p, "Vas muy rápido, espera un momento.");
            return;
        }
        io.dispatch(
            [work = std::move(work)]() mutable {
                std::pair<std::optional<Result>, Failure> out;
                try {
                    out.first = work();
                } catch (const std::exception& e) {
                    out.second = {e.what(), rp::domain::backendDown(e)};
                }
                return out;
            },
            [this, ticket, done = std::move(done), orphan = std::move(orphan),
             failed = std::move(failed)](std::pair<std::optional<Result>, Failure> out) mutable {
                IPlayer* player = core.getPlayers().get(ticket.playerId);
                if (!player || !sessions.find(ticket)) {
                    if constexpr (!std::is_same_v<Orphan, std::nullptr_t>) {
                        if (out.first) orphan(std::move(*out.first));
                    }
                    return;
                }
                if (!out.first) {
                    if (!broke(*player, ticket, out.second)) return;
                    if constexpr (!std::is_same_v<Failed, std::nullptr_t>) failed(*player);
                    return;
                }
                done(*player, ticket, std::move(*out.first));
            });
    }

private:
    struct Failure {
        std::string what;
        bool backendDown = false;
    };

    /// Logs a failed call and tells the player. False when they have to leave.
    bool broke(IPlayer& player, rp::core::SessionTicket ticket, const Failure& failure);

    static constexpr std::size_t kClientLineLimit = 144;

    std::vector<std::pair<rp::core::SessionTicket, TimePoint>> kicks_;
    int errors_ = 0;
    std::unordered_map<int, rp::domain::Watch> watched_;
    std::unordered_map<int, rp::domain::Window> calls_;
};

}  // namespace rp::features
