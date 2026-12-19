#include "infrastructure/guide_gateway.hpp"

#include "common/types.pb.h"
#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

GuideGateway::GuideGateway(const Rpc& rpc)
    : rpc_(rpc), stub_(rp::guide::GuideService::NewStub(rpc.channel())) {}

std::optional<rp::domain::GuideStep> GuideGateway::advance(const rp::domain::Credentials& who,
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

}  // namespace rp::infrastructure
