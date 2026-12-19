#pragma once

#include <cstdint>
#include <string>

namespace rp::core {

enum class SessionState : std::uint8_t {
    Connecting = 0,
    Authenticating,
    CharacterSelect,
    LoadingCharacter,
    InGame,
    Disconnecting
};

/// Tracks a connected player's lifecycle to prevent race conditions and dupes.
class PlayerSession {
public:
    explicit PlayerSession(int playerId) : playerId_(playerId) {}

    int playerId() const noexcept { return playerId_; }
    SessionState state() const noexcept { return state_; }
    const std::string& accountId() const noexcept { return accountId_; }
    const std::string& sessionToken() const noexcept { return sessionToken_; }
    const std::string& characterId() const noexcept { return characterId_; }
    bool isDirty() const noexcept { return dirty_; }

    bool canTransitionTo(SessionState next) const noexcept {
        if (next == SessionState::Disconnecting) return true;
        switch (state_) {
            case SessionState::Connecting:
                return next == SessionState::Authenticating;
            case SessionState::Authenticating:
                return next == SessionState::CharacterSelect || next == SessionState::Connecting;
            case SessionState::CharacterSelect:
                return next == SessionState::LoadingCharacter;
            case SessionState::LoadingCharacter:
                return next == SessionState::InGame || next == SessionState::CharacterSelect;
            case SessionState::InGame:
                return next == SessionState::CharacterSelect;
            case SessionState::Disconnecting:
                return false;
        }
        return false;
    }

    bool transitionTo(SessionState next) noexcept {
        if (!canTransitionTo(next)) return false;
        state_ = next;
        return true;
    }

    void bindAccount(std::string accountId, std::string sessionToken) {
        accountId_ = std::move(accountId);
        sessionToken_ = std::move(sessionToken);
    }

    void bindCharacter(std::string characterId) {
        characterId_ = std::move(characterId);
    }

    void markDirty() noexcept { dirty_ = true; }
    void clearDirty() noexcept { dirty_ = false; }

private:
    int playerId_;
    SessionState state_{SessionState::Connecting};
    std::string accountId_;
    std::string sessionToken_;
    std::string characterId_;
    bool dirty_{false};
};

}  // namespace rp::core
