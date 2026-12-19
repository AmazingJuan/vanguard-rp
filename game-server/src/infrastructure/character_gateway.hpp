#pragma once

#include <string>

#include "character/character.grpc.pb.h"
#include "domain/character.hpp"
#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

/// Characters of a logged-in account.
class CharacterGateway {
public:
    explicit CharacterGateway(const Rpc& rpc)
        : rpc_(rpc), stub_(rp::character::CharacterService::NewStub(rpc.channel())) {}

    rp::domain::CharacterList listCharacters(const rp::domain::Credentials& who) {
        rp::character::ListCharactersRequest request;
        request.set_account_id(who.accountId);
        request.set_session_token(who.token);
        rp::character::ListCharactersResponse response;
        rpc_.call(*stub_, &rp::character::CharacterService::Stub::ListCharacters, request, response);
        Rpc::requireOk(response.status());
        rp::domain::CharacterList out{{}, response.can_create()};
        for (const auto& c : response.characters()) out.characters.push_back({c.id(), c.name()});
        return out;
    }

    rp::domain::CreateResult createCharacter(const rp::domain::Credentials& who,
                                             const std::string& name) {
        rp::character::CreateCharacterRequest request;
        request.set_account_id(who.accountId);
        request.set_session_token(who.token);
        request.set_name(name);
        rp::character::CreateCharacterResponse response;
        rpc_.call(*stub_, &rp::character::CharacterService::Stub::CreateCharacter, request, response);
        if (response.status() == rp::common::STATUS_CODE_OK) {
            return {true, response.character().id(), {}};
        }
        if (response.message().empty()) Rpc::requireOk(response.status());
        return {false, {}, response.message()};
    }

    rp::domain::CharacterData loadCharacter(const rp::domain::Credentials& who,
                                            const std::string& characterId) {
        rp::character::LoadCharacterRequest request;
        request.set_account_id(who.accountId);
        request.set_session_token(who.token);
        request.set_character_id(characterId);
        rp::character::LoadCharacterResponse response;
        rpc_.call(*stub_, &rp::character::CharacterService::Stub::LoadCharacter, request, response);
        Rpc::requireOk(response.status());
        const auto& c = response.character();
        const auto& t = c.transform();
        return {c.id(), c.name(), c.skin_id(), static_cast<int>(c.cash()),
                {c.health(), c.armor(), t.position().x(), t.position().y(), t.position().z(),
                 t.angle(), t.interior(), t.virtual_world()},
                {c.respawn().position().x(), c.respawn().position().y(), c.respawn().position().z(),
                 c.respawn().angle()}};
    }

    /// Besides saving, the backend pays for time played: the answer carries the news.
    rp::character::SaveCharacterStateResponse saveCharacter(const rp::domain::Credentials& who,
                                                            const std::string& characterId,
                                                            const rp::domain::CharacterState& state) {
        rp::character::SaveCharacterStateRequest request;
        request.set_account_id(who.accountId);
        request.set_session_token(who.token);
        request.set_character_id(characterId);
        request.set_health(state.health);
        request.set_armor(state.armor);
        request.set_dead(state.dead);
        auto* transform = request.mutable_transform();
        transform->mutable_position()->set_x(state.x);
        transform->mutable_position()->set_y(state.y);
        transform->mutable_position()->set_z(state.z);
        transform->set_angle(state.angle);
        transform->set_interior(state.interior);
        transform->set_virtual_world(state.virtualWorld);
        rp::character::SaveCharacterStateResponse response;
        rpc_.call(*stub_, &rp::character::CharacterService::Stub::SaveCharacterState, request,
             response);
        Rpc::requireOk(response.status());
        return response;
    }

private:
    const Rpc& rpc_;
    std::unique_ptr<rp::character::CharacterService::Stub> stub_;
};

}  // namespace rp::infrastructure
