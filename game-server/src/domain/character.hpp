#pragma once

#include <string>
#include <vector>

namespace rp::domain {

struct Credentials {
    std::string accountId;
    std::string token;
};

enum class AuthStatus { Ok, WrongPassword, AlreadyOnline, TooManyAttempts, Banned, Rejected };

struct AuthResult {
    AuthStatus status;
    Credentials credentials;
    std::string message;  // written by the backend, shown to the player
};

struct CharacterSummary {
    std::string id;
    std::string name;
};

struct CharacterList {
    std::vector<CharacterSummary> characters;
    bool canCreate;
};

struct CreateResult {
    bool ok;
    std::string characterId;
    std::string message;  // why it was rejected
};

/// What the game server reports back when saving.
struct CharacterState {
    float health;
    float armor;
    float x, y, z;
    float angle;
    int interior;
    int virtualWorld;
    bool dead = false;
};

struct SpawnPoint {
    float x, y, z;
    float angle;
};

struct CharacterData {
    std::string id;
    std::string name;
    int skin;
    int cash;
    CharacterState state;
    SpawnPoint respawn;
};

}  // namespace rp::domain
