#pragma once

#include <sdk.hpp>

#include <chrono>
#include <string>
#include <utility>
#include <vector>

#include "features/feature.hpp"

namespace rp::infrastructure {
class AccountGateway;
}

namespace rp::features {

class PlayerTasks;

/// Keeps sessions alive, and cleans up those of a previous run of this server.
class SessionKeeper final : public Feature {
public:
    SessionKeeper(PlayerTasks& tasks, rp::infrastructure::AccountGateway& accounts);
    void attach() override;
    void onTick(TimePoint now) override;

private:
    static constexpr std::chrono::seconds kEvery{30};

    PlayerTasks& tasks_;
    rp::infrastructure::AccountGateway& accounts_;
    TimePoint lastBeat_{};
};

}  // namespace rp::features
