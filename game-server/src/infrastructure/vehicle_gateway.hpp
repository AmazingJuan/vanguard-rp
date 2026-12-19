#pragma once

#include <string>
#include <vector>

#include "common/types.pb.h"
#include "domain/character.hpp"
#include "domain/vehicle.hpp"
#include "vehicles/vehicles.grpc.pb.h"

namespace rp::infrastructure {

class Rpc;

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
    explicit VehicleGateway(const Rpc& rpc);
    rp::vehicles::ListVehiclesResponse list();
    rp::vehicles::ReportVehiclesResponse report(const rp::vehicles::ReportVehiclesRequest& request);
    rp::vehicles::DescribeVehicleResponse describe(const VehicleTarget& target);
    rp::vehicles::VehicleResult use(const VehicleTarget& target, rp::domain::VehicleAction action,
                                    const std::string& targetCharacterId, long long amount);
    rp::vehicles::VehicleResult buy(const VehicleTarget& target, const std::string& key);
    rp::vehicles::TrunkResponse trunk(const VehicleTarget& target);
    rp::vehicles::VehicleResult moveTrunk(const VehicleTarget& target, const std::string& item, bool intoTrunk);

private:
    using Stub = rp::vehicles::VehicleService::Stub;

    static rp::vehicles::VehicleRequest request(const VehicleTarget& t);

    const Rpc& rpc_;
    std::unique_ptr<Stub> stub_;
};

}  // namespace rp::infrastructure
