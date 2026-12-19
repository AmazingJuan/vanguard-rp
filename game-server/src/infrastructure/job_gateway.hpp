#pragma once

#include <string>

#include "domain/character.hpp"
#include "jobs/jobs.grpc.pb.h"

namespace rp::infrastructure {

class Rpc;

struct Position {
    float x, y, z;
};

/// Jobs. Refusals are normal answers, with the reason in `message`.
class JobGateway {
public:
    explicit JobGateway(const Rpc& rpc);

    /// The three orders the depot offers now (or "simple": a new person's only choice).
    rp::jobs::OffersResponse offers(const rp::domain::Credentials& who, const std::string& characterId, Position at);

    /// `offer` (1 to 3) of the offers seen in `slot`; 0 takes a normal parcel.
    rp::jobs::DeliveryResponse delivery(bool starting, const rp::domain::Credentials& who,
                                        const std::string& characterId, Position at, int offer = 0,
                                        long long slot = 0);

    /// `condition` is how the parcel is (0 to 100); only fragile parcels care.
    rp::jobs::PayResponse endDelivery(bool finishing, const rp::domain::Credentials& who,
                                      const std::string& characterId, Position at, int condition = 100);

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
