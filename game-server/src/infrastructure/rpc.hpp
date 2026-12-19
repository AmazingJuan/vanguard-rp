#pragma once

#include <grpcpp/grpcpp.h>

#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "common/types.pb.h"

namespace rp::infrastructure {

/// The connection to the backend. Every call carries the shared secret and a
/// deadline, and throws on failure. Blocking: use it from dispatcher workers only.
class Rpc {
public:
    static constexpr std::chrono::seconds kDeadline{5};
    static constexpr std::chrono::seconds kStartupDeadline{30};

    Rpc(const std::string& address, std::string secret, std::string serverId)
        : channel_(connect(address)),
          secret_(std::move(secret)),
          serverId_(std::move(serverId)) {}

    const std::shared_ptr<grpc::Channel>& channel() const { return channel_; }
    const std::string& serverId() const { return serverId_; }

    template <typename Stub, typename Method, typename Request, typename Response>
    void call(Stub& stub, Method method, const Request& request, Response& response,
              std::chrono::seconds deadline = kDeadline) const {
        grpc::ClientContext context;
        context.AddMetadata("x-server-secret", secret_);
        context.set_deadline(std::chrono::system_clock::now() + deadline);
        context.set_wait_for_ready(deadline == kStartupDeadline);
        const grpc::Status status = (stub.*method)(&context, request, &response);
        if (!status.ok()) {
            throw std::runtime_error("backend: " + status.error_message());
        }
    }

    static void requireOk(rp::common::StatusCode status) {
        if (status != rp::common::STATUS_CODE_OK) {
            throw std::runtime_error("backend: status " + std::to_string(status));
        }
    }

private:
    static std::shared_ptr<grpc::Channel> connect(const std::string& address) {
        grpc::ChannelArguments args;
        args.SetMaxReceiveMessageSize(16 * 1024 * 1024);  // the whole mapping comes in one answer
        return grpc::CreateCustomChannel(address, grpc::InsecureChannelCredentials(), args);
    }

    std::shared_ptr<grpc::Channel> channel_;
    std::string secret_;
    std::string serverId_;
};

}  // namespace rp::infrastructure
