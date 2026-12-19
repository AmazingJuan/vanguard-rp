#pragma once

#include <string>
#include <utility>
#include <vector>

#include "auth/auth.grpc.pb.h"
#include "domain/character.hpp"
#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

/// Accounts and sessions.
class AccountGateway {
public:
    explicit AccountGateway(const Rpc& rpc)
        : rpc_(rpc), stub_(rp::auth::AuthService::NewStub(rpc.channel())) {}

    /// Waits for the backend to come up, since it may start after the game server.
    std::string ping() {
        rp::auth::PingRequest request;
        request.set_server_id(rpc_.serverId());
        rp::auth::PingResponse response;
        rpc_.call(*stub_, &rp::auth::AuthService::Stub::Ping, request, response, Rpc::kStartupDeadline);
        return response.message();
    }

    int resetSessions() {
        rp::auth::ResetSessionsRequest request;
        request.set_server_id(rpc_.serverId());
        rp::auth::ResetSessionsResponse response;
        rpc_.call(*stub_, &rp::auth::AuthService::Stub::ResetSessions, request, response);
        return response.released();
    }

    bool accountExists(const std::string& username) {
        rp::auth::AccountExistsRequest request;
        request.set_username(username);
        rp::auth::AccountExistsResponse response;
        rpc_.call(*stub_, &rp::auth::AuthService::Stub::AccountExists, request, response);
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

    void logout(const std::string& accountId, const std::string& token) {
        rp::auth::LogoutRequest request;
        request.set_account_id(accountId);
        request.set_session_token(token);
        rp::auth::LogoutResponse response;
        rpc_.call(*stub_, &rp::auth::AuthService::Stub::Logout, request, response);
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
        rpc_.call(*stub_, &rp::auth::AuthService::Stub::Heartbeat, request, response);
        return {response.lost_account_ids().begin(), response.lost_account_ids().end()};
    }

private:
    template <typename Request, typename Method>
    rp::domain::AuthResult authenticate(Method method, const std::string& username,
                                        const std::string& password, const std::string& ip) {
        Request request;
        request.set_username(username);
        request.set_password(password);
        request.set_ip_address(ip);
        request.set_server_id(rpc_.serverId());
        rp::auth::AuthResponse response;
        rpc_.call(*stub_, method, request, response);
        using rp::domain::AuthStatus;
        switch (response.status()) {
            case rp::common::STATUS_CODE_OK:
                return {AuthStatus::Ok, {response.account_id(), response.session_token()}, {}};
            case rp::common::STATUS_CODE_INVALID_CREDENTIALS:
                return {AuthStatus::WrongPassword, {}, response.message()};
            case rp::common::STATUS_CODE_ALREADY_ONLINE:
                return {AuthStatus::AlreadyOnline, {}, response.message()};
            case rp::common::STATUS_CODE_BANNED:
                return {AuthStatus::Banned, {}, response.message()};
            case rp::common::STATUS_CODE_TOO_MANY_ATTEMPTS:
                return {AuthStatus::TooManyAttempts, {}, response.message()};
            default:
                return {AuthStatus::Rejected, {}, response.message()};
        }
    }

    const Rpc& rpc_;
    std::unique_ptr<rp::auth::AuthService::Stub> stub_;
};

}  // namespace rp::infrastructure
