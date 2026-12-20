#include "infrastructure/work_gateway.hpp"

#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

WorkGateway::WorkGateway(const Rpc& rpc) : rpc_(rpc), stub_(rp::work::WorkService::NewStub(rpc.channel())) {}

rp::work::WorkListResponse WorkGateway::list(const Worker& me) {
    rp::work::WorkListResponse response;
    rpc_.call(*stub_, &Stub::List, request(me), response);
    return response;
}

rp::work::RunResponse WorkGateway::start(const Worker& me, const std::string& kind) {
    auto call = request(me);
    call.set_kind(kind);
    rp::work::RunResponse response;
    rpc_.call(*stub_, &Stub::Start, call, response);
    return response;
}

rp::work::RunResponse WorkGateway::join(const Worker& me, int run) {
    auto call = request(me);
    call.set_run(run);
    rp::work::RunResponse response;
    rpc_.call(*stub_, &Stub::Join, call, response);
    return response;
}

rp::work::RunResponse WorkGateway::current(const Worker& me) {
    rp::work::RunResponse response;
    rpc_.call(*stub_, &Stub::Current, request(me), response);
    return response;
}

rp::work::RunResponse WorkGateway::leave(const Worker& me, int run) {
    auto call = request(me);
    call.set_run(run);
    rp::work::RunResponse response;
    rpc_.call(*stub_, &Stub::Leave, call, response);
    return response;
}

rp::work::ArriveResponse WorkGateway::arrive(const Worker& me, int run, int stop, const std::vector<std::string>& present) {
    auto call = request(me);
    call.set_run(run);
    call.set_stop(stop);
    for (const auto& character : present) call.add_present(character);
    rp::work::ArriveResponse response;
    rpc_.call(*stub_, &Stub::Arrive, call, response);
    return response;
}

rp::work::WorkRequest WorkGateway::request(const Worker& me) {
    rp::work::WorkRequest r;
    r.set_account_id(me.who.accountId);
    r.set_session_token(me.who.token);
    r.set_character_id(me.characterId);
    r.mutable_at()->set_x(me.at.x);
    r.mutable_at()->set_y(me.at.y);
    r.mutable_at()->set_z(me.at.z);
    return r;
}

}  // namespace rp::infrastructure
