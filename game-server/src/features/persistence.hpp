#pragma once

#include <sdk.hpp>

#include <chrono>
#include <optional>

#include "character/character.pb.h"
#include "core/session_registry.hpp"
#include "domain/character.hpp"
#include "features/feature.hpp"

namespace rp::core {
class PlayerSession;
}

namespace rp::infrastructure {
class AccountGateway;
class CharacterGateway;
}

namespace rp::features {

class PlayerTasks;

/// Saves characters periodically and on leave, then closes their session.
class Persistence final : public Feature {
public:
    Persistence(PlayerTasks& tasks, rp::infrastructure::AccountGateway& accounts,
                rp::infrastructure::CharacterGateway& characters);

    /// A crash loses at most one interval.
    void onTick(TimePoint now) override;
    void onLeave(IPlayer& player, const rp::core::PlayerSession& session) override;

private:
    static constexpr std::chrono::seconds kSaveEvery{30};

    /// A save that paid for time played says so.
    void paid(rp::core::SessionTicket ticket, const rp::character::SaveCharacterStateResponse& saved);
    static rp::domain::Credentials credentials(const rp::core::PlayerSession& s);

    /// Nothing to save until the character is actually standing in the world.
    static std::optional<rp::domain::CharacterState> snapshot(
        IPlayer& player, const rp::core::PlayerSession& session);

    PlayerTasks& tasks_;
    rp::infrastructure::AccountGateway& accounts_;
    rp::infrastructure::CharacterGateway& characters_;
    TimePoint lastSave_{};
};

}  // namespace rp::features
