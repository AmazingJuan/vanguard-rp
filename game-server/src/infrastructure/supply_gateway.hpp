#pragma once

#include <string>

#include "domain/character.hpp"
#include "infrastructure/job_gateway.hpp"
#include "supply/supply.grpc.pb.h"

namespace rp::infrastructure {

class Rpc;

/// The food chain. Refusals are normal answers, with the reason in `message`.
class SupplyGateway {
public:
    explicit SupplyGateway(const Rpc& rpc);
    rp::supply::HarvestResponse harvest(const rp::domain::Credentials& who, const std::string& characterId,
                                        Position at);
    rp::supply::FreightResponse freight(bool starting, const rp::domain::Credentials& who,
                                        const std::string& characterId, Position at);
    rp::supply::FreightPayResponse endFreight(bool finishing, const rp::domain::Credentials& who,
                                              const std::string& characterId, Position at);

private:
    using Stub = rp::supply::SupplyService::Stub;

    static rp::supply::SupplyRequest request(const rp::domain::Credentials& who,
                                             const std::string& characterId, Position at);

    const Rpc& rpc_;
    std::unique_ptr<Stub> stub_;
};

}  // namespace rp::infrastructure
