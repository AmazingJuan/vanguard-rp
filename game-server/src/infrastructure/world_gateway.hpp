#pragma once

#include <string>
#include <vector>

#include "common/types.pb.h"
#include "domain/character.hpp"
#include "domain/door.hpp"
#include "world/world.grpc.pb.h"

namespace rp::infrastructure {

class Rpc;

struct DoorList {
    std::vector<rp::domain::Door> doors;
    std::vector<std::string> interiors;
};

struct DoorMenu {
    std::string message;  // set when refused
    std::string title;
    std::vector<rp::domain::DoorOption> options;
};

struct DoorResult {
    bool ok;
    std::string message;
    bool changed;
    long long cash;
};

/// Doors. The backend keeps them and decides what may be done with each.
class WorldGateway {
public:
    explicit WorldGateway(const Rpc& rpc);
    DoorList listDoors();
    DoorMenu describeDoor(const rp::domain::Credentials& who, const std::string& characterId,
                          int doorId);
    DoorResult useDoor(const rp::domain::Credentials& who, const std::string& characterId, int doorId,
                       rp::domain::DoorAction action, const std::string& targetId, long long amount);
    DoorResult createDoor(const rp::domain::Credentials& who, const std::string& characterId,
                          const std::string& name, const std::string& interior,
                          const rp::domain::Spot& at);

private:
    template <typename Request>
    static void fill(Request& request, const rp::domain::Credentials& who,
                     const std::string& characterId) {
        request.set_account_id(who.accountId);
        request.set_session_token(who.token);
        request.set_character_id(characterId);
    }

    static rp::domain::Spot spot(const rp::common::Transform& t);
    static DoorResult result(const rp::world::DoorResult& r);

    const Rpc& rpc_;
    std::unique_ptr<rp::world::WorldService::Stub> stub_;
};

}  // namespace rp::infrastructure
