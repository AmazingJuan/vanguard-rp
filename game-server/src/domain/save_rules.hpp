#pragma once

#include "domain/character.hpp"

namespace rp::domain {

/// Someone who leaves while dead wakes up at the hospital; saving zero health
/// would kill them again on every login.
inline CharacterState stateToSave(CharacterState current, bool dead) {
    if (dead || current.health <= 0.0f) {
        current = {100.0f, 0.0f, 1172.0f, -1323.3f, 15.4f, 270.0f, 0, 0};
    }
    return current;
}

}  // namespace rp::domain
