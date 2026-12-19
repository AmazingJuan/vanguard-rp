#pragma once

#include <optional>
#include <string>
#include <vector>

#include "admin/admin.grpc.pb.h"
#include "domain/admin_command.hpp"
#include "domain/character.hpp"
#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

/// Asks the backend whether a staff action is allowed.
class AdminGateway {
public:
    explicit AdminGateway(const Rpc& rpc)
        : rpc_(rpc), stub_(rp::admin::AdminService::NewStub(rpc.channel())) {}

    /// Returns why it was refused, or nothing when it may be carried out.
    std::optional<std::string> authorize(const rp::domain::Credentials& who,
                                         const std::string& characterId,
                                         rp::domain::StaffAction action,
                                         const std::string& targetCharacterId,
                                         const std::string& reason, int hours) {
        rp::admin::AuthorizeRequest request;
        request.set_account_id(who.accountId);
        request.set_session_token(who.token);
        request.set_character_id(characterId);
        request.set_action(toProto(action));
        request.set_target_character_id(targetCharacterId);
        request.set_reason(reason);
        request.set_ban_hours(hours);
        rp::admin::AuthorizeResponse response;
        rpc_.call(*stub_, &rp::admin::AdminService::Stub::Authorize, request, response);
        if (response.status() == rp::common::STATUS_CODE_OK) return std::nullopt;
        return response.message();
    }

    /// Records a catch and returns who on the staff is connected.
    std::vector<std::string> reportCheat(const std::string& accountId, const std::string& characterId,
                                         const std::string& kind, const std::string& detail) {
        rp::admin::CheatRequest request;
        request.set_account_id(accountId);
        request.set_character_id(characterId);
        request.set_kind(kind);
        request.set_detail(detail);
        rp::admin::CheatResponse response;
        rpc_.call(*stub_, &rp::admin::AdminService::Stub::ReportCheat, request, response);
        return {response.staff_account_ids().begin(), response.staff_account_ids().end()};
    }

private:
    static rp::admin::Action toProto(rp::domain::StaffAction action) {
        switch (action) {
            case rp::domain::StaffAction::Kick: return rp::admin::ACTION_KICK;
            case rp::domain::StaffAction::Ban: return rp::admin::ACTION_BAN;
            case rp::domain::StaffAction::Goto: return rp::admin::ACTION_GOTO;
            case rp::domain::StaffAction::Bring: return rp::admin::ACTION_BRING;
            case rp::domain::StaffAction::Suicide: return rp::admin::ACTION_SUICIDE;
            case rp::domain::StaffAction::Teleport: return rp::admin::ACTION_TELEPORT;
            case rp::domain::StaffAction::Spectate: return rp::admin::ACTION_SPECTATE;
            case rp::domain::StaffAction::StopSpectating: break;  // needs no permission
        }
        return rp::admin::ACTION_UNSPECIFIED;
    }

    const Rpc& rpc_;
    std::unique_ptr<rp::admin::AdminService::Stub> stub_;
};

}  // namespace rp::infrastructure
