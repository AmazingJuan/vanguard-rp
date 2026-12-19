#pragma once

#include <string>

#include "domain/character.hpp"
#include "infrastructure/job_gateway.hpp"
#include "infrastructure/rpc.hpp"
#include "supply/supply.grpc.pb.h"

namespace rp::infrastructure {

/// The food chain. Refusals are normal answers, with the reason in `message`.
class SupplyGateway {
public:
    explicit SupplyGateway(const Rpc& rpc)
        : rpc_(rpc), stub_(rp::supply::SupplyService::NewStub(rpc.channel())) {}

    rp::supply::HarvestResponse harvest(const rp::domain::Credentials& who, const std::string& characterId,
                                        Position at) {
        rp::supply::HarvestResponse response;
        rpc_.call(*stub_, &Stub::Harvest, request(who, characterId, at), response);
        return response;
    }

    rp::supply::FreightResponse freight(bool starting, const rp::domain::Credentials& who,
                                        const std::string& characterId, Position at) {
        rp::supply::FreightResponse response;
        rpc_.call(*stub_, starting ? &Stub::StartFreight : &Stub::CurrentFreight,
                  request(who, characterId, at), response);
        return response;
    }

    rp::supply::FreightPayResponse endFreight(bool finishing, const rp::domain::Credentials& who,
                                              const std::string& characterId, Position at) {
        rp::supply::FreightPayResponse response;
        rpc_.call(*stub_, finishing ? &Stub::FinishFreight : &Stub::CancelFreight,
                  request(who, characterId, at), response);
        return response;
    }

private:
    using Stub = rp::supply::SupplyService::Stub;

    static rp::supply::SupplyRequest request(const rp::domain::Credentials& who,
                                             const std::string& characterId, Position at) {
        rp::supply::SupplyRequest r;
        r.set_account_id(who.accountId);
        r.set_session_token(who.token);
        r.set_character_id(characterId);
        r.mutable_at()->set_x(at.x);
        r.mutable_at()->set_y(at.y);
        r.mutable_at()->set_z(at.z);
        return r;
    }

    const Rpc& rpc_;
    std::unique_ptr<Stub> stub_;
};

}  // namespace rp::infrastructure
