#pragma once

#include <grpcpp/grpcpp.h>

#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "auth/auth.grpc.pb.h"
#include "character/character.grpc.pb.h"
#include "domain/character.hpp"

namespace rp::infrastructure {

/// Blocking gRPC calls: use them only from AsyncDispatcher workers.
/// Every call carries the shared secret and a deadline, and throws on failure.
class BackendClient {
public:
    BackendClient(const std::string& address, std::string secret, std::string serverId)
        : channel_(grpc::CreateChannel(address, grpc::InsecureChannelCredentials())),
          stub_(rp::auth::AuthService::NewStub(channel_)),
          characters_(rp::character::CharacterService::NewStub(channel_)),
          secret_(std::move(secret)),
          serverId_(std::move(serverId)) {}

    /// Waits for the backend to come up, since it may start after the game server.
    std::string ping() {
        rp::auth::PingRequest request;
        request.set_server_id(serverId_);
        rp::auth::PingResponse response;
        call(*stub_, &rp::auth::AuthService::Stub::Ping, request, response, kStartupDeadline);
        return response.message();
    }

    int resetSessions() {
        rp::auth::ResetSessionsRequest request;
        request.set_server_id(serverId_);
        rp::auth::ResetSessionsResponse response;
        call(*stub_, &rp::auth::AuthService::Stub::ResetSessions, request, response);
        return response.released();
    }

    bool accountExists(const std::string& username) {
        rp::auth::AccountExistsRequest request;
        request.set_username(username);
        rp::auth::AccountExistsResponse response;
        call(*stub_, &rp::auth::AuthService::Stub::AccountExists, request, response);
        return response.exists();
    }

    rp::domain::AuthResult login(const std::string& username, const std::string& password,
                                 const std::string& ip) {
        return authenticate<rp::auth::LoginRequest>(
            &rp::auth::AuthService::Stub::Login, username, password, ip);
    }

    rp::domain::AuthResult registerAccount(const std::string& username,
                                           const std::string& password, const std::string& ip) {
        return authenticate<rp::auth::RegisterRequest>(
            &rp::auth::AuthService::Stub::Register, username, password, ip);
    }

    rp::domain::CharacterList listCharacters(const rp::domain::Credentials& who) {
        rp::character::ListCharactersRequest request;
        request.set_account_id(who.accountId);
        request.set_session_token(who.token);
        rp::character::ListCharactersResponse response;
        call(*characters_, &rp::character::CharacterService::Stub::ListCharacters, request, response);
        requireOk(response.status());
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
        call(*characters_, &rp::character::CharacterService::Stub::CreateCharacter, request, response);
        if (response.status() == rp::common::STATUS_CODE_OK) {
            return {true, response.character().id(), {}};
        }
        if (response.message().empty()) requireOk(response.status());
        return {false, {}, response.message()};
    }

    rp::domain::CharacterData loadCharacter(const rp::domain::Credentials& who,
                                            const std::string& characterId) {
        rp::character::LoadCharacterRequest request;
        request.set_account_id(who.accountId);
        request.set_session_token(who.token);
        request.set_character_id(characterId);
        rp::character::LoadCharacterResponse response;
        call(*characters_, &rp::character::CharacterService::Stub::LoadCharacter, request, response);
        requireOk(response.status());
        const auto& c = response.character();
        const auto& t = c.transform();
        return {c.id(), c.name(), c.skin_id(), static_cast<int>(c.cash()),
                {c.health(), c.armor(), t.position().x(), t.position().y(), t.position().z(),
                 t.angle(), t.interior(), t.virtual_world()},
                {c.respawn().position().x(), c.respawn().position().y(), c.respawn().position().z(),
                 c.respawn().angle()}};
    }

    void saveCharacter(const rp::domain::Credentials& who, const std::string& characterId,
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
        call(*characters_, &rp::character::CharacterService::Stub::SaveCharacterState, request,
             response);
        requireOk(response.status());
    }

    void logout(const std::string& accountId, const std::string& token) {
        rp::auth::LogoutRequest request;
        request.set_account_id(accountId);
        request.set_session_token(token);
        rp::auth::LogoutResponse response;
        call(*stub_, &rp::auth::AuthService::Stub::Logout, request, response);
    }

    /// Takes (accountId, token) pairs and returns the accounts whose session was lost.
    std::vector<std::string> heartbeat(
        const std::vector<std::pair<std::string, std::string>>& sessions) {
        rp::auth::HeartbeatRequest request;
        for (const auto& [accountId, token] : sessions) {
            auto* ref = request.add_sessions();
            ref->set_account_id(accountId);
            ref->set_session_token(token);
        }
        rp::auth::HeartbeatResponse response;
        call(*stub_, &rp::auth::AuthService::Stub::Heartbeat, request, response);
        return {response.lost_account_ids().begin(), response.lost_account_ids().end()};
    }

private:
    static constexpr std::chrono::seconds kDeadline{5};
    static constexpr std::chrono::seconds kStartupDeadline{30};

    static void requireOk(rp::common::StatusCode status) {
        if (status != rp::common::STATUS_CODE_OK) {
            throw std::runtime_error("backend: status " + std::to_string(status));
        }
    }

    template <typename Request, typename Method>
    rp::domain::AuthResult authenticate(Method method, const std::string& username,
                                        const std::string& password, const std::string& ip) {
        Request request;
        request.set_username(username);
        request.set_password(password);
        request.set_ip_address(ip);
        request.set_server_id(serverId_);
        rp::auth::AuthResponse response;
        call(*stub_, method, request, response);
        using rp::domain::AuthStatus;
        switch (response.status()) {
            case rp::common::STATUS_CODE_OK:
                return {AuthStatus::Ok, {response.account_id(), response.session_token()}, {}};
            case rp::common::STATUS_CODE_INVALID_CREDENTIALS:
                return {AuthStatus::WrongPassword, {}, response.message()};
            case rp::common::STATUS_CODE_ALREADY_ONLINE:
                return {AuthStatus::AlreadyOnline, {}, response.message()};
            case rp::common::STATUS_CODE_TOO_MANY_ATTEMPTS:
                return {AuthStatus::TooManyAttempts, {}, response.message()};
            default:
                return {AuthStatus::Rejected, {}, response.message()};
        }
    }

    template <typename Stub, typename Method, typename Request, typename Response>
    void call(Stub& stub, Method method, const Request& request, Response& response,
              std::chrono::seconds deadline = kDeadline) {
        grpc::ClientContext context;
        context.AddMetadata("x-server-secret", secret_);
        context.set_deadline(std::chrono::system_clock::now() + deadline);
        context.set_wait_for_ready(deadline == kStartupDeadline);
        const grpc::Status status = (stub.*method)(&context, request, &response);
        if (!status.ok()) {
            throw std::runtime_error("backend: " + status.error_message());
        }
    }

    std::shared_ptr<grpc::Channel> channel_;
    std::unique_ptr<rp::auth::AuthService::Stub> stub_;
    std::unique_ptr<rp::character::CharacterService::Stub> characters_;
    std::string secret_;
    std::string serverId_;
};

}  // namespace rp::infrastructure
