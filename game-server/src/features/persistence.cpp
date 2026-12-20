#include "features/persistence.hpp"

#include "core/player_session.hpp"
#include "features/player_tasks.hpp"
#include "features/progress.hpp"
#include "infrastructure/account_gateway.hpp"
#include "infrastructure/character_gateway.hpp"

namespace rp::features {

Persistence::Persistence(PlayerTasks& tasks, rp::infrastructure::AccountGateway& accounts,
                         rp::infrastructure::CharacterGateway& characters)
    : tasks_(tasks), accounts_(accounts), characters_(characters) {}

void Persistence::onTick(TimePoint now) {
    if (now - lastSave_ < kSaveEvery) return;
    lastSave_ = now;
    tasks_.sessions.forEach([this](rp::core::SessionTicket ticket, rp::core::PlayerSession& s) {
        IPlayer* player = tasks_.core.getPlayers().get(ticket.playerId);
        if (!player) return;
        const auto state = snapshot(*player, s);
        if (!state) return;
        tasks_.run(
            ticket,
            [this, who = credentials(s), character = s.characterId(), state = *state] {
                return characters_.saveCharacter(who, character, state);
            },
            [this](IPlayer&, rp::core::SessionTicket t, rp::character::SaveCharacterStateResponse saved) { paid(t, saved); },
            nullptr,
            [this, ticket](IPlayer& p) {  // nobody plays on without being saved
                PlayerTasks::say(p, "No se pudo guardar tu personaje. Vuelve a entrar en un momento.");
                tasks_.kickSoon(ticket, "save failed");
            });
    });
}

void Persistence::onLeave(IPlayer& player, const rp::core::PlayerSession& session) {
    if (session.accountId().empty()) return;
    // One job, so the save happens while the session is still valid.
    tasks_.io.dispatch(
        [this, who = credentials(session), character = session.characterId(),
         state = snapshot(player, session),
         also = also_ && !session.characterId().empty() ? also_(player, session) : std::function<void()>()] {
            try {
                if (also) also();
            } catch (const std::exception&) {
                // The character is worth saving even when this was not possible.
            }
            if (state) characters_.saveCharacter(who, character, *state);
            accounts_.logout(who.accountId, who.token);
        },
        [] {});
}

void Persistence::paid(rp::core::SessionTicket ticket, const rp::character::SaveCharacterStateResponse& saved) {
    if (saved.progress().notes().empty() || !tasks_.sessions.find(ticket)) return;
    IPlayer* player = tasks_.core.getPlayers().get(ticket.playerId);
    if (!player) return;
    showCash(*player, saved.cash());
    announce(*player, saved.progress());
}

rp::domain::Credentials Persistence::credentials(const rp::core::PlayerSession& s) {
    return {s.accountId(), s.sessionToken()};
}

std::optional<rp::domain::CharacterState> Persistence::snapshot(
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

}  // namespace rp::features
