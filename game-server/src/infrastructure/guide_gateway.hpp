#pragma once

#include <optional>
#include <string>

#include "domain/character.hpp"
#include "domain/guide.hpp"
#include "guide/guide.grpc.pb.h"

namespace rp::infrastructure {

class Rpc;

/// First steps of a new character.
class GuideGateway {
public:
    explicit GuideGateway(const Rpc& rpc);

    /// Notes `event` and returns the current step, or nothing if it was refused.
    std::optional<rp::domain::GuideStep> advance(const rp::domain::Credentials& who,
                                                 const std::string& characterId,
                                                 rp::guide::GuideEvent event);

private:
    const Rpc& rpc_;
    std::unique_ptr<rp::guide::GuideService::Stub> stub_;
};

}  // namespace rp::infrastructure
