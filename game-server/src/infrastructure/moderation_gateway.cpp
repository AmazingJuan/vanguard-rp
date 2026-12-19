#include "infrastructure/moderation_gateway.hpp"

#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

ModerationGateway::ModerationGateway(const Rpc& rpc)
    : rpc_(rpc), stub_(rp::moderation::ModerationService::NewStub(rpc.channel())) {}

ModerationGateway::Request ModerationGateway::request(const rp::domain::Credentials& who, const std::string& characterId) {
    Request r;
    r.set_account_id(who.accountId);
    r.set_session_token(who.token);
    r.set_character_id(characterId);
    return r;
}

ModerationGateway::Response ModerationGateway::call(Method method, const Request& request) {
    Response response;
    rpc_.call(*stub_, method, request, response);
    return response;
}

rp::moderation::ReportsResponse ModerationGateway::openReports(const Request& request) {
    rp::moderation::ReportsResponse response;
    rpc_.call(*stub_, &Stub::OpenReports, request, response);
    return response;
}

}  // namespace rp::infrastructure
