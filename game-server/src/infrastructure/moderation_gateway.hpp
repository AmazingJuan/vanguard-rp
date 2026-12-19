#pragma once

#include <string>

#include "domain/character.hpp"
#include "moderation/moderation.grpc.pb.h"

namespace rp::infrastructure {

class Rpc;

/// Reports, the watch list and sanctions. The backend checks the caller's rank.
class ModerationGateway {
public:
    using Stub = rp::moderation::ModerationService::Stub;
    using Request = rp::moderation::ModerationRequest;
    using Response = rp::moderation::ModerationResponse;
    using Method = grpc::Status (Stub::*)(grpc::ClientContext*, const Request&, Response*);

    explicit ModerationGateway(const Rpc& rpc);
    static Request request(const rp::domain::Credentials& who, const std::string& characterId);
    Response call(Method method, const Request& request);
    rp::moderation::ReportsResponse openReports(const Request& request);

private:
    const Rpc& rpc_;
    std::unique_ptr<Stub> stub_;
};

}  // namespace rp::infrastructure
