#pragma once

#include <string>

#include "domain/character.hpp"
#include "jobs/jobs.grpc.pb.h"

namespace rp::infrastructure {

class Rpc;

struct Position {
    float x, y, z;
};

/// Fishing. Refusals are normal answers, with the reason in `message`.
class JobGateway {
public:
    explicit JobGateway(const Rpc& rpc);

    /// The line goes into the water: what is in the hand from now on (the rod).
    rp::jobs::CastResponse cast(const rp::domain::Credentials& who, const std::string& characterId, Position at);

    /// Something bites: what the fight will be like (and nothing of what is on the hook).
    rp::jobs::HookResponse hook(const rp::domain::Credentials& who, const std::string& characterId, Position at);

    /// The fight is over, won or not; resolves the hook once.
    rp::jobs::CatchResponse land(const rp::domain::Credentials& who, const std::string& characterId, Position at,
                                 bool won, int durationMs);

private:
    using Stub = rp::jobs::JobService::Stub;

    static rp::jobs::JobRequest request(const rp::domain::Credentials& who,
                                        const std::string& characterId, Position at);

    const Rpc& rpc_;
    std::unique_ptr<Stub> stub_;
};

}  // namespace rp::infrastructure
