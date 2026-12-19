#pragma once

#include <optional>
#include <string>
#include <vector>

#include "admin/admin.grpc.pb.h"
#include "domain/admin_command.hpp"
#include "domain/character.hpp"

namespace rp::infrastructure {

class Rpc;

/// Asks the backend whether a staff action is allowed.
class AdminGateway {
public:
    explicit AdminGateway(const Rpc& rpc);

    /// Returns why it was refused, or nothing when it may be carried out.
    std::optional<std::string> authorize(const rp::domain::Credentials& who,
                                         const std::string& characterId,
                                         rp::domain::StaffAction action,
                                         const std::string& targetCharacterId,
                                         const std::string& reason, int hours);

    /// Records a catch and returns who on the staff is connected.
    std::vector<std::string> reportCheat(const std::string& accountId, const std::string& characterId,
                                         const std::string& kind, const std::string& detail);
private:
    static rp::admin::Action toProto(rp::domain::StaffAction action);

    const Rpc& rpc_;
    std::unique_ptr<rp::admin::AdminService::Stub> stub_;
};

}  // namespace rp::infrastructure
