#pragma once

#include <sdk.hpp>

#include <algorithm>
#include <chrono>
#include <string>

#include "features/feature.hpp"
#include "ops/ops.grpc.pb.h"

namespace rp::infrastructure {
class Rpc;
}

namespace rp::features {

class PlayerTasks;

/// Measures the gap between server ticks and tells the backend every half minute.
class Telemetry final : public Feature {
public:
    Telemetry(PlayerTasks& tasks, const rp::infrastructure::Rpc& rpc);
    void onTick(TimePoint now) override;

private:
    PlayerTasks& tasks_;
    const rp::infrastructure::Rpc& rpc_;
    std::unique_ptr<rp::ops::OpsService::Stub> stub_;
    TimePoint lastTick_{}, lastSent_{};
    float longest_ = 0, total_ = 0;
    unsigned ticks_ = 0;
};

}  // namespace rp::features
