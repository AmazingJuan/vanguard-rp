#pragma once

#include <string>

#include "character/character.grpc.pb.h"
#include "domain/character.hpp"

namespace rp::infrastructure {

class Rpc;

/// Characters of a logged-in account.
class CharacterGateway {
public:
    explicit CharacterGateway(const Rpc& rpc);
    rp::domain::CharacterList listCharacters(const rp::domain::Credentials& who);
    rp::domain::CreateResult createCharacter(const rp::domain::Credentials& who,
                                             const std::string& name);
    rp::domain::CharacterData loadCharacter(const rp::domain::Credentials& who,
                                            const std::string& characterId);

    /// Besides saving, the backend pays for time played: the answer carries the news.
    rp::character::SaveCharacterStateResponse saveCharacter(const rp::domain::Credentials& who,
                                                            const std::string& characterId,
                                                            const rp::domain::CharacterState& state);

private:
    const Rpc& rpc_;
    std::unique_ptr<rp::character::CharacterService::Stub> stub_;
};

}  // namespace rp::infrastructure
