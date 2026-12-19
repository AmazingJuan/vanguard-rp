#include "infrastructure/account_gateway.hpp"

#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

AccountGateway::AccountGateway(const Rpc& rpc)
    : rpc_(rpc), stub_(rp::auth::AuthService::NewStub(rpc.channel())) {}

std::string AccountGateway::ping() {
    rp::auth::PingRequest request;
    request.set_server_id(rpc_.serverId());
    rp::auth::PingResponse response;
    rpc_.call(*stub_, &rp::auth::AuthService::Stub::Ping, request, response, Rpc::kStartupDeadline);
    return response.message();
}

int AccountGateway::resetSessions() {
    rp::auth::ResetSessionsRequest request;
    request.set_server_id(rpc_.serverId());
    rp::auth::ResetSessionsResponse response;
    rpc_.call(*stub_, &rp::auth::AuthService::Stub::ResetSessions, request, response);
    return response.released();
}

bool AccountGateway::accountExists(const std::string& username) {
    rp::auth::AccountExistsRequest request;
    request.set_username(username);
    rp::auth::AccountExistsResponse response;
    rpc_.call(*stub_, &rp::auth::AuthService::Stub::AccountExists, request, response);
    return response.exists();
}

rp::domain::AuthResult AccountGateway::login(const std::string& username, const std::string& password,
                                             const std::string& ip) {
    return authenticate<rp::auth::LoginRequest>(
        &rp::auth::AuthService::Stub::Login, username, password, ip);
}

rp::domain::AuthResult AccountGateway::registerAccount(const std::string& username,
                                                       const std::string& password, const std::string& ip) {
    return authenticate<rp::auth::RegisterRequest>(
        &rp::auth::AuthService::Stub::Register, username, password, ip);
}

void AccountGateway::logout(const std::string& accountId, const std::string& token) {
    rp::auth::LogoutRequest request;
    request.set_account_id(accountId);
    request.set_session_token(token);
    rp::auth::LogoutResponse response;
    rpc_.call(*stub_, &rp::auth::AuthService::Stub::Logout, request, response);
}

std::vector<std::string> AccountGateway::heartbeat(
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

}  // namespace rp::infrastructure
