#pragma once

#include <string>

namespace rp::domain {

struct Credentials {
    std::string accountId;
    std::string token;
};

enum class AuthStatus { Ok, WrongPassword, AlreadyOnline, Rejected };

struct AuthResult {
    AuthStatus status;
    Credentials credentials;
};

struct CharacterSummary {
    std::string id;
    std::string name;
};

enum class CreateStatus { Ok, NameTaken, InvalidName };

struct CreateResult {
    CreateStatus status;
    std::string characterId;
};

/// What the game server reports back when saving.
struct CharacterState {
    float health;
    float armor;
    float x, y, z;
    float angle;
    int interior;
    int virtualWorld;
};

struct CharacterData {
    std::string id;
    std::string name;
    int skin;
    int cash;
    CharacterState state;
};

}  // namespace rp::domain
