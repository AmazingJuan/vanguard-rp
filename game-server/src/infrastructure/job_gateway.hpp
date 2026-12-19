#pragma once

#include <string>

#include "domain/character.hpp"
#include "infrastructure/rpc.hpp"
#include "jobs/jobs.grpc.pb.h"

namespace rp::infrastructure {

struct Position {
    float x, y, z;
};

/// Jobs. Refusals are normal answers, with the reason in `message`.
class JobGateway {
public:
    explicit JobGateway(const Rpc& rpc)
        : rpc_(rpc), stub_(rp::jobs::JobService::NewStub(rpc.channel())) {}

    /// The three orders the depot offers now (or "simple": a new person's only choice).
    rp::jobs::OffersResponse offers(const rp::domain::Credentials& who, const std::string& characterId, Position at) {
        rp::jobs::OffersResponse response;
        rpc_.call(*stub_, &Stub::Offers, request(who, characterId, at), response);
        return response;
    }

    /// `offer` (1 to 3) of the offers seen in `slot`; 0 takes a normal parcel.
    rp::jobs::DeliveryResponse delivery(bool starting, const rp::domain::Credentials& who,
                                        const std::string& characterId, Position at, int offer = 0,
                                        long long slot = 0) {
        auto call = request(who, characterId, at);
        call.set_offer(offer);
        call.set_slot(slot);
        rp::jobs::DeliveryResponse response;
        rpc_.call(*stub_, starting ? &Stub::StartDelivery : &Stub::CurrentDelivery, call, response);
        return response;
    }

    /// `condition` is how the parcel is (0 to 100); only fragile parcels care.
    rp::jobs::PayResponse endDelivery(bool finishing, const rp::domain::Credentials& who,
                                      const std::string& characterId, Position at, int condition = 100) {
        auto call = request(who, characterId, at);
        call.set_condition(condition);
        rp::jobs::PayResponse response;
        rpc_.call(*stub_, finishing ? &Stub::FinishDelivery : &Stub::CancelDelivery, call, response);
        return response;
    }

    /// Something bites: what the fight will be like (and nothing of what is on the hook).
    rp::jobs::HookResponse hook(const rp::domain::Credentials& who, const std::string& characterId, Position at) {
        rp::jobs::HookResponse response;
        rpc_.call(*stub_, &Stub::Hook, request(who, characterId, at), response);
        return response;
    }

    /// The fight is over, won or not; resolves the hook once.
    rp::jobs::CatchResponse land(const rp::domain::Credentials& who, const std::string& characterId, Position at,
                                 bool won, int durationMs) {
        auto call = request(who, characterId, at);
        call.set_won(won);
        call.set_duration_ms(durationMs);
        rp::jobs::CatchResponse response;
        rpc_.call(*stub_, &Stub::Land, call, response);
        return response;
    }

private:
    using Stub = rp::jobs::JobService::Stub;

    static rp::jobs::JobRequest request(const rp::domain::Credentials& who,
                                        const std::string& characterId, Position at) {
        rp::jobs::JobRequest r;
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
