#pragma once

#include <string>
#include <utility>
#include <vector>

#include "auth/auth.grpc.pb.h"
#include "common/types.pb.h"
#include "domain/character.hpp"

namespace rp::infrastructure {

class Rpc;

/// Accounts and sessions.
class AccountGateway {
public:
    explicit AccountGateway(const Rpc& rpc);

    /// Waits for the backend to come up, since it may start after the game server.
    std::string ping();
    int resetSessions();
    bool accountExists(const std::string& username);
    rp::domain::AuthResult login(const std::string& username, const std::string& password,
                                 const std::string& ip);
    rp::domain::AuthResult registerAccount(const std::string& username,
                                           const std::string& password, const std::string& ip);
    void logout(const std::string& accountId, const std::string& token);

    /// Takes (accountId, token) pairs and returns the accounts whose session was lost.
    std::vector<std::string> heartbeat(
        const std::vector<std::pair<std::string, std::string>>& sessions);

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
