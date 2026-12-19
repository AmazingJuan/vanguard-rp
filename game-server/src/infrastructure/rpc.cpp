#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

Rpc::Rpc(const std::string& address, std::string secret, std::string serverId)
    : channel_(connect(address)),
      secret_(std::move(secret)),
      serverId_(std::move(serverId)) {}

void Rpc::requireOk(rp::common::StatusCode status) {
    if (status != rp::common::STATUS_CODE_OK) {
        throw std::runtime_error("backend: status " + std::to_string(status));
    }
}

std::shared_ptr<grpc::Channel> Rpc::connect(const std::string& address) {
    grpc::ChannelArguments args;
    args.SetMaxReceiveMessageSize(16 * 1024 * 1024);  // the whole mapping comes in one answer
    return grpc::CreateCustomChannel(address, grpc::InsecureChannelCredentials(), args);
}

}  // namespace rp::infrastructure
