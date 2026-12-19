#pragma once

#include <sdk.hpp>

#include <chrono>
#include <optional>

#include "domain/character.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"
#include "features/progress.hpp"
#include "infrastructure/account_gateway.hpp"
#include "infrastructure/character_gateway.hpp"

namespace rp::features {

/// Saves characters periodically and on leave, then closes their session.
class Persistence final : public Feature {
public:
    Persistence(PlayerTasks& tasks, rp::infrastructure::AccountGateway& accounts,
                rp::infrastructure::CharacterGateway& characters)
        : tasks_(tasks), accounts_(accounts), characters_(characters) {}

    /// A crash loses at most one interval.
    void onTick(TimePoint now) override {
        if (now - lastSave_ < kSaveEvery) return;
        lastSave_ = now;
        tasks_.sessions.forEach([this](rp::core::SessionTicket ticket, rp::core::PlayerSession& s) {
            IPlayer* player = tasks_.core.getPlayers().get(ticket.playerId);
            if (!player) return;
            const auto state = snapshot(*player, s);
            if (!state) return;
            tasks_.io.dispatch(
                [this, who = credentials(s), character = s.characterId(), state = *state] {
                    return characters_.saveCharacter(who, character, state);
                },
                [this, ticket](rp::character::SaveCharacterStateResponse saved) { paid(ticket, saved); });
        });
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession& session) override {
        if (session.accountId().empty()) return;
        // One job, so the save happens while the session is still valid.
        tasks_.io.dispatch(
            [this, who = credentials(session), character = session.characterId(),
             state = snapshot(player, session)] {
                if (state) characters_.saveCharacter(who, character, *state);
                accounts_.logout(who.accountId, who.token);
            },
            [] {});
    }

private:
    static constexpr std::chrono::seconds kSaveEvery{30};

    /// A save that paid for time played says so.
    void paid(rp::core::SessionTicket ticket, const rp::character::SaveCharacterStateResponse& saved) {
        if (saved.progress().notes().empty() || !tasks_.sessions.find(ticket)) return;
        IPlayer* player = tasks_.core.getPlayers().get(ticket.playerId);
        if (!player) return;
        showCash(*player, saved.cash());
        announce(*player, saved.progress());
    }

    static rp::domain::Credentials credentials(const rp::core::PlayerSession& s) {
        return {s.accountId(), s.sessionToken()};
    }

    /// Nothing to save until the character is actually standing in the world.
    static std::optional<rp::domain::CharacterState> snapshot(
        IPlayer& player, const rp::core::PlayerSession& session) {
        if (session.characterId().empty()) return std::nullopt;
        const PlayerState mode = player.getState();
        const bool dead = mode == PlayerState_Wasted;
        if (!dead && mode != PlayerState_OnFoot && mode != PlayerState_Driver &&
            mode != PlayerState_Passenger && mode != PlayerState_Spawned) {
            return std::nullopt;
        }
        const Vector3 at = player.getPosition();
        return rp::domain::CharacterState{
            player.getHealth(), player.getArmour(), at.x, at.y, at.z,
            player.getRotation().ToEuler().z, static_cast<int>(player.getInterior()),
            player.getVirtualWorld(), dead};
    }

    PlayerTasks& tasks_;
    rp::infrastructure::AccountGateway& accounts_;
    rp::infrastructure::CharacterGateway& characters_;
    TimePoint lastSave_{};
};

}  // namespace rp::features
