#include "infrastructure/job_gateway.hpp"

#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

JobGateway::JobGateway(const Rpc& rpc)
    : rpc_(rpc), stub_(rp::jobs::JobService::NewStub(rpc.channel())) {}

rp::jobs::OffersResponse JobGateway::offers(const rp::domain::Credentials& who, const std::string& characterId, Position at) {
    rp::jobs::OffersResponse response;
    rpc_.call(*stub_, &Stub::Offers, request(who, characterId, at), response);
    return response;
}

rp::jobs::DeliveryResponse JobGateway::delivery(bool starting, const rp::domain::Credentials& who,
                                                const std::string& characterId, Position at, int offer,
                                                long long slot) {
    auto call = request(who, characterId, at);
    call.set_offer(offer);
    call.set_slot(slot);
    rp::jobs::DeliveryResponse response;
    rpc_.call(*stub_, starting ? &Stub::StartDelivery : &Stub::CurrentDelivery, call, response);
    return response;
}

rp::jobs::PayResponse JobGateway::endDelivery(bool finishing, const rp::domain::Credentials& who,
                                              const std::string& characterId, Position at, int condition) {
    auto call = request(who, characterId, at);
    call.set_condition(condition);
    rp::jobs::PayResponse response;
    rpc_.call(*stub_, finishing ? &Stub::FinishDelivery : &Stub::CancelDelivery, call, response);
    return response;
}

rp::jobs::HookResponse JobGateway::hook(const rp::domain::Credentials& who, const std::string& characterId, Position at) {
    rp::jobs::HookResponse response;
    rpc_.call(*stub_, &Stub::Hook, request(who, characterId, at), response);
    return response;
}

rp::jobs::CatchResponse JobGateway::land(const rp::domain::Credentials& who, const std::string& characterId, Position at,
                                         bool won, int durationMs) {
    auto call = request(who, characterId, at);
    call.set_won(won);
    call.set_duration_ms(durationMs);
    rp::jobs::CatchResponse response;
    rpc_.call(*stub_, &Stub::Land, call, response);
    return response;
}

rp::jobs::JobRequest JobGateway::request(const rp::domain::Credentials& who,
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

}  // namespace rp::infrastructure
