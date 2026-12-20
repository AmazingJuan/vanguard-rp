#pragma once

#include <memory>
#include <string>
#include <vector>

#include "domain/character.hpp"
#include "infrastructure/job_gateway.hpp"
#include "work/work.grpc.pb.h"

namespace rp::infrastructure {

class Rpc;

/// Who asks, and from where.
struct Worker {
    rp::domain::Credentials who;
    std::string characterId;
    Position at;
};

/// Jobs along a route. Refusals are normal answers, with the reason in `message`.
class WorkGateway {
public:
    explicit WorkGateway(const Rpc& rpc);

    rp::work::WorkListResponse list(const Worker& me);
    rp::work::RunResponse start(const Worker& me, const std::string& kind);
    rp::work::RunResponse join(const Worker& me, int run);
    rp::work::RunResponse current(const Worker& me);
    rp::work::RunResponse leave(const Worker& me, int run);

    /// `present`: the characters of the crew beside the stop.
    rp::work::ArriveResponse arrive(const Worker& me, int run, int stop, const std::vector<std::string>& present);

private:
    using Stub = rp::work::WorkService::Stub;

    static rp::work::WorkRequest request(const Worker& me);

    const Rpc& rpc_;
    std::unique_ptr<Stub> stub_;
};

}  // namespace rp::infrastructure
