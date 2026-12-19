#pragma once

#include <string>

#include "domain/character.hpp"
#include "infrastructure/rpc.hpp"
#include "moderation/moderation.grpc.pb.h"

namespace rp::infrastructure {

/// Reports, the watch list and sanctions. The backend checks the caller's rank.
class ModerationGateway {
public:
    using Stub = rp::moderation::ModerationService::Stub;
    using Request = rp::moderation::ModerationRequest;
    using Response = rp::moderation::ModerationResponse;
    using Method = grpc::Status (Stub::*)(grpc::ClientContext*, const Request&, Response*);

    explicit ModerationGateway(const Rpc& rpc)
        : rpc_(rpc), stub_(rp::moderation::ModerationService::NewStub(rpc.channel())) {}

    static Request request(const rp::domain::Credentials& who, const std::string& characterId) {
        Request r;
        r.set_account_id(who.accountId);
        r.set_session_token(who.token);
        r.set_character_id(characterId);
        return r;
    }

    Response call(Method method, const Request& request) {
        Response response;
        rpc_.call(*stub_, method, request, response);
        return response;
    }

    rp::moderation::ReportsResponse openReports(const Request& request) {
        rp::moderation::ReportsResponse response;
        rpc_.call(*stub_, &Stub::OpenReports, request, response);
        return response;
    }

private:
    const Rpc& rpc_;
    std::unique_ptr<Stub> stub_;
};

}  // namespace rp::infrastructure
