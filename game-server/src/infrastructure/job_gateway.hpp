#pragma once

#include <chrono>
#include <string>
#include <thread>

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

    rp::jobs::DeliveryResponse delivery(bool starting, const rp::domain::Credentials& who,
                                        const std::string& characterId, Position at) {
        rp::jobs::DeliveryResponse response;
        rpc_.call(*stub_, starting ? &Stub::StartDelivery : &Stub::CurrentDelivery,
                  request(who, characterId, at), response);
        return response;
    }

    rp::jobs::PayResponse endDelivery(bool finishing, const rp::domain::Credentials& who,
                                      const std::string& characterId, Position at) {
        rp::jobs::PayResponse response;
        rpc_.call(*stub_, finishing ? &Stub::FinishDelivery : &Stub::CancelDelivery,
                  request(who, characterId, at), response);
        return response;
    }

    rp::jobs::CatchResponse fish(const rp::domain::Credentials& who, const std::string& characterId,
                                 Position at) {
        // Stopgap until the fight is drawn: the wait a fight would take, then landing it.
        rp::jobs::HookResponse hook;
        rpc_.call(*stub_, &Stub::Hook, request(who, characterId, at), hook);
        rp::jobs::CatchResponse response;
        if (hook.status() != rp::common::STATUS_CODE_OK || !hook.bite()) {
            response.set_status(hook.status());
            response.set_message(hook.message());
            return response;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(hook.fatigue_ms() + 300));
        auto land = request(who, characterId, at);
        land.set_won(true);
        land.set_duration_ms(hook.fatigue_ms());
        rpc_.call(*stub_, &Stub::Land, land, response);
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
