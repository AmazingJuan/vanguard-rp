#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

static_assert(rp::domain::kDeadlineExceeded == grpc::StatusCode::DEADLINE_EXCEEDED);
static_assert(rp::domain::kUnavailable == grpc::StatusCode::UNAVAILABLE);

Rpc::Rpc(const std::string& address, std::string secret, std::string serverId)
    : channel_(connect(address)),
      secret_(std::move(secret)),
      serverId_(std::move(serverId)) {}

void Rpc::requireOk(rp::common::StatusCode status) {
    if (status != rp::common::STATUS_CODE_OK) {
        throw rp::domain::BackendError("backend: status " + std::to_string(status), false);
    }
}

std::shared_ptr<grpc::Channel> Rpc::connect(const std::string& address) {
    grpc::ChannelArguments args;
    args.SetMaxReceiveMessageSize(16 * 1024 * 1024);  // the whole mapping comes in one answer
    return grpc::CreateCustomChannel(address, grpc::InsecureChannelCredentials(), args);
}

}  // namespace rp::infrastructure
