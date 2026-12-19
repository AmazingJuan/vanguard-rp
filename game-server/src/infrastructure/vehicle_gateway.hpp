#pragma once

#include <string>
#include <vector>

#include "domain/character.hpp"
#include "domain/vehicle.hpp"
#include "infrastructure/rpc.hpp"
#include "vehicles/vehicles.grpc.pb.h"

namespace rp::infrastructure {

/// A request about one vehicle: who asks, where they are and how it looks.
struct VehicleTarget {
    rp::domain::Credentials who;
    std::string characterId;
    int vehicleId = 0;
    rp::common::Vector3 at;
    bool present = false;  // the vehicle is in the world, so `state` is real
    rp::vehicles::VehicleState state;
};

/// Vehicles. The backend keeps them and decides what may be done with each.
class VehicleGateway {
public:
    explicit VehicleGateway(const Rpc& rpc)
        : rpc_(rpc), stub_(rp::vehicles::VehicleService::NewStub(rpc.channel())) {}

    rp::vehicles::ListVehiclesResponse list() {
        rp::vehicles::ListVehiclesResponse response;
        rpc_.call(*stub_, &Stub::ListVehicles, rp::vehicles::ListVehiclesRequest{}, response,
                  Rpc::kStartupDeadline);
        return response;
    }

    rp::vehicles::ReportVehiclesResponse report(const rp::vehicles::ReportVehiclesRequest& request) {
        rp::vehicles::ReportVehiclesResponse response;
        rpc_.call(*stub_, &Stub::ReportVehicles, request, response);
        return response;
    }

    rp::vehicles::DescribeVehicleResponse describe(const VehicleTarget& target) {
        rp::vehicles::DescribeVehicleResponse response;
        rpc_.call(*stub_, &Stub::DescribeVehicle, request(target), response);
        return response;
    }

    rp::vehicles::VehicleResult use(const VehicleTarget& target, rp::domain::VehicleAction action,
                                    const std::string& targetCharacterId, long long amount) {
        rp::vehicles::UseVehicleRequest r;
        *r.mutable_vehicle() = request(target);
        r.set_action(static_cast<rp::vehicles::VehicleAction>(action));
        r.set_target_character_id(targetCharacterId);
        r.set_amount(amount);
        rp::vehicles::VehicleResult response;
        rpc_.call(*stub_, &Stub::UseVehicle, r, response);
        return response;
    }

    rp::vehicles::VehicleResult buy(const VehicleTarget& target, const std::string& key) {
        rp::vehicles::BuyVehicleRequest r;
        r.set_account_id(target.who.accountId);
        r.set_session_token(target.who.token);
        r.set_character_id(target.characterId);
        r.set_key(key);
        *r.mutable_at() = target.at;
        rp::vehicles::VehicleResult response;
        rpc_.call(*stub_, &Stub::BuyVehicle, r, response);
        return response;
    }

    rp::vehicles::TrunkResponse trunk(const VehicleTarget& target) {
        rp::vehicles::TrunkResponse response;
        rpc_.call(*stub_, &Stub::GetTrunk, request(target), response);
        return response;
    }

    rp::vehicles::VehicleResult moveTrunk(const VehicleTarget& target, const std::string& item, bool intoTrunk) {
        rp::vehicles::MoveTrunkRequest r;
        *r.mutable_vehicle() = request(target);
        r.set_item(item);
        r.set_into_trunk(intoTrunk);
        rp::vehicles::VehicleResult response;
        rpc_.call(*stub_, &Stub::MoveTrunk, r, response);
        return response;
    }

private:
    using Stub = rp::vehicles::VehicleService::Stub;

    static rp::vehicles::VehicleRequest request(const VehicleTarget& t) {
        rp::vehicles::VehicleRequest r;
        r.set_account_id(t.who.accountId);
        r.set_session_token(t.who.token);
        r.set_character_id(t.characterId);
        r.set_vehicle_id(t.vehicleId);
        *r.mutable_at() = t.at;
        if (t.present) *r.mutable_state() = t.state;
        return r;
    }

    const Rpc& rpc_;
    std::unique_ptr<Stub> stub_;
};

}  // namespace rp::infrastructure
