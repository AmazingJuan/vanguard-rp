#pragma once

#include <string>
#include <vector>

#include "domain/character.hpp"
#include "domain/door.hpp"
#include "infrastructure/rpc.hpp"
#include "world/world.grpc.pb.h"

namespace rp::infrastructure {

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
    explicit WorldGateway(const Rpc& rpc)
        : rpc_(rpc), stub_(rp::world::WorldService::NewStub(rpc.channel())) {}

    DoorList listDoors() {
        rp::world::ListDoorsRequest request;
        rp::world::ListDoorsResponse response;
        rpc_.call(*stub_, &rp::world::WorldService::Stub::ListDoors, request, response,
                  Rpc::kStartupDeadline);
        DoorList out;
        for (const auto& d : response.doors()) {
            out.doors.push_back({d.id(), d.name(), spot(d.outside()), spot(d.inside()),
                                 d.price(), d.owned(), d.shop()});
        }
        out.interiors.assign(response.interiors().begin(), response.interiors().end());
        return out;
    }

    DoorMenu describeDoor(const rp::domain::Credentials& who, const std::string& characterId,
                          int doorId) {
        rp::world::DoorRequest request;
        fill(request, who, characterId);
        request.set_door_id(doorId);
        rp::world::DescribeDoorResponse response;
        rpc_.call(*stub_, &rp::world::WorldService::Stub::DescribeDoor, request, response);
        if (response.status() != rp::common::STATUS_CODE_OK) return {response.message(), {}, {}};
        DoorMenu menu{{}, response.title(), {}};
        for (const auto& o : response.options()) {
            menu.options.push_back({static_cast<rp::domain::DoorAction>(o.action()), o.amount()});
        }
        return menu;
    }

    DoorResult useDoor(const rp::domain::Credentials& who, const std::string& characterId, int doorId,
                       rp::domain::DoorAction action, const std::string& targetId, long long amount) {
        rp::world::UseDoorRequest request;
        fill(request, who, characterId);
        request.set_door_id(doorId);
        request.set_action(static_cast<rp::world::DoorAction>(action));
        request.set_target_character_id(targetId);
        request.set_amount(amount);
        rp::world::DoorResult response;
        rpc_.call(*stub_, &rp::world::WorldService::Stub::UseDoor, request, response);
        return result(response);
    }

    DoorResult createDoor(const rp::domain::Credentials& who, const std::string& characterId,
                          const std::string& name, const std::string& interior,
                          const rp::domain::Spot& at) {
        rp::world::CreateDoorRequest request;
        fill(request, who, characterId);
        request.set_name(name);
        request.set_interior(interior);
        auto* outside = request.mutable_outside();
        outside->mutable_position()->set_x(at.x);
        outside->mutable_position()->set_y(at.y);
        outside->mutable_position()->set_z(at.z);
        outside->set_angle(at.angle);
        outside->set_interior(at.interior);
        outside->set_virtual_world(at.virtualWorld);
        rp::world::DoorResult response;
        rpc_.call(*stub_, &rp::world::WorldService::Stub::CreateDoor, request, response);
        return result(response);
    }

private:
    template <typename Request>
    static void fill(Request& request, const rp::domain::Credentials& who,
                     const std::string& characterId) {
        request.set_account_id(who.accountId);
        request.set_session_token(who.token);
        request.set_character_id(characterId);
    }

    static rp::domain::Spot spot(const rp::common::Transform& t) {
        return {t.position().x(), t.position().y(), t.position().z(), t.angle(), t.interior(),
                t.virtual_world()};
    }

    static DoorResult result(const rp::world::DoorResult& r) {
        return {r.status() == rp::common::STATUS_CODE_OK, r.message(), r.changed(), r.cash()};
    }

    const Rpc& rpc_;
    std::unique_ptr<rp::world::WorldService::Stub> stub_;
};

}  // namespace rp::infrastructure
