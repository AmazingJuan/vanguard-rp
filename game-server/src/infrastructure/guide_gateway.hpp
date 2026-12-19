#pragma once

#include <optional>
#include <string>

#include "domain/character.hpp"
#include "domain/guide.hpp"
#include "guide/guide.grpc.pb.h"
#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

/// First steps of a new character.
class GuideGateway {
public:
    explicit GuideGateway(const Rpc& rpc)
        : rpc_(rpc), stub_(rp::guide::GuideService::NewStub(rpc.channel())) {}

    /// Notes `event` and returns the current step, or nothing if it was refused.
    std::optional<rp::domain::GuideStep> advance(const rp::domain::Credentials& who,
                                                 const std::string& characterId,
                                                 rp::guide::GuideEvent event) {
        rp::guide::GuideRequest request;
        request.set_account_id(who.accountId);
        request.set_session_token(who.token);
        request.set_character_id(characterId);
        request.set_event(event);
        rp::guide::GuideResponse response;
        rpc_.call(*stub_, &rp::guide::GuideService::Stub::Advance, request, response);
        if (response.status() != rp::common::STATUS_CODE_OK) return std::nullopt;
        switch (response.step()) {
            case rp::guide::GUIDE_STEP_SPEAK: return rp::domain::GuideStep::Speak;
            case rp::guide::GUIDE_STEP_DEPOT: return rp::domain::GuideStep::Depot;
            case rp::guide::GUIDE_STEP_DELIVER: return rp::domain::GuideStep::Deliver;
            default: return rp::domain::GuideStep::Done;
        }
    }

private:
    const Rpc& rpc_;
    std::unique_ptr<rp::guide::GuideService::Stub> stub_;
};

}  // namespace rp::infrastructure
