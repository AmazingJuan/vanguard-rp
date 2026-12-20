#include "infrastructure/job_gateway.hpp"

#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

JobGateway::JobGateway(const Rpc& rpc)
    : rpc_(rpc), stub_(rp::jobs::JobService::NewStub(rpc.channel())) {}

rp::jobs::CastResponse JobGateway::cast(const rp::domain::Credentials& who, const std::string& characterId, Position at) {
    rp::jobs::CastResponse response;
    rpc_.call(*stub_, &Stub::Cast, request(who, characterId, at), response);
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
