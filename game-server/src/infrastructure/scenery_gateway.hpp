#pragma once

#include <optional>
#include <string>
#include <vector>

#include "common/types.pb.h"
#include "domain/character.hpp"
#include "domain/places.hpp"
#include "domain/scenery.hpp"
#include "scenery/scenery.grpc.pb.h"

namespace rp::infrastructure {

class Rpc;

struct SceneryReload {
    std::string message;
    std::optional<rp::domain::Scenery> scenery;  // empty when refused
    std::vector<std::string> warnings;
};

/// The mapping of the world. The backend reads and checks the map files.
class SceneryGateway {
public:
    explicit SceneryGateway(const Rpc& rpc);
    rp::domain::Scenery load();
    SceneryReload reload(const rp::domain::Credentials& who, const std::string& characterId);

private:
    static rp::domain::Point point(const rp::common::Vector3& v) { return {v.x(), v.y(), v.z()}; }

    static rp::domain::Scenery read(const rp::scenery::Scenery& s);

    const Rpc& rpc_;
    std::unique_ptr<rp::scenery::SceneryService::Stub> stub_;
};

}  // namespace rp::infrastructure
