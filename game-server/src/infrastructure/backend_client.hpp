#pragma once

#include <grpcpp/grpcpp.h>

#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "auth/auth.grpc.pb.h"

namespace rp::infrastructure {

/// Blocking gRPC calls: use them only from AsyncDispatcher workers.
/// Every call carries the shared secret and a deadline, and throws on failure.
class BackendClient {
public:
    BackendClient(const std::string& address, std::string secret, std::string serverId)
        : stub_(rp::auth::AuthService::NewStub(
              grpc::CreateChannel(address, grpc::InsecureChannelCredentials()))),
          secret_(std::move(secret)),
          serverId_(std::move(serverId)) {}

    /// Waits for the backend to come up, since it may start after the game server.
    std::string ping() {
        rp::auth::PingRequest request;
        request.set_server_id(serverId_);
        rp::auth::PingResponse response;
        call(&rp::auth::AuthService::Stub::Ping, request, response, kStartupDeadline);
        return response.message();
    }

    int resetSessions() {
        rp::auth::ResetSessionsRequest request;
        request.set_server_id(serverId_);
        rp::auth::ResetSessionsResponse response;
        call(&rp::auth::AuthService::Stub::ResetSessions, request, response);
        return response.released();
    }

    void logout(const std::string& accountId, const std::string& token) {
        rp::auth::LogoutRequest request;
        request.set_account_id(accountId);
        request.set_session_token(token);
        rp::auth::LogoutResponse response;
        call(&rp::auth::AuthService::Stub::Logout, request, response);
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
        call(&rp::auth::AuthService::Stub::Heartbeat, request, response);
        return {response.lost_account_ids().begin(), response.lost_account_ids().end()};
    }

private:
    static constexpr std::chrono::seconds kDeadline{5};
    static constexpr std::chrono::seconds kStartupDeadline{30};

    template <typename Method, typename Request, typename Response>
    void call(Method method, const Request& request, Response& response,
              std::chrono::seconds deadline = kDeadline) {
        grpc::ClientContext context;
        context.AddMetadata("x-server-secret", secret_);
        context.set_deadline(std::chrono::system_clock::now() + deadline);
        context.set_wait_for_ready(deadline == kStartupDeadline);
        const grpc::Status status = (stub_.get()->*method)(&context, request, &response);
        if (!status.ok()) {
            throw std::runtime_error("backend: " + status.error_message());
        }
    }

    std::unique_ptr<rp::auth::AuthService::Stub> stub_;
    std::string secret_;
    std::string serverId_;
};

}  // namespace rp::infrastructure
