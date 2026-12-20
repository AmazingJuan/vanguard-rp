#pragma once

#include <sdk.hpp>

#include <chrono>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "domain/anticheat.hpp"
#include "features/feature.hpp"

namespace rp::core {
class PlayerSession;
}

namespace rp::infrastructure {
class AdminGateway;
}

namespace rp::features {

class PlayerTasks;

/// Puts back what a client changes on its own and tells the staff. Three strikes in a
/// minute is a kick.
class Anticheat final : public Feature, public PlayerUpdateEventHandler, public PlayerTextEventHandler {
public:
    Anticheat(PlayerTasks& tasks, rp::infrastructure::AdminGateway& admin) : tasks_(tasks), admin_(admin) {}

    void attach() override;
    void detach() override;
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override;
    /// Who knows which weapons someone should have, and gives them back after a reset.
    void weapons(std::function<bool(IPlayer&, int, TimePoint)> allowed, std::function<void(IPlayer&)> restore) {
        allowed_ = std::move(allowed);
        restore_ = std::move(restore);
    }

    bool onPlayerUpdate(IPlayer& player, TimePoint now) override;
    bool onPlayerCommandText(IPlayer& player, StringView) override;

private:
    static constexpr int kStrikes = 3;
    static constexpr int kCommandsPerWindow = 15;

    struct Seen {
        rp::domain::Window strikes{std::chrono::seconds(60)};
        rp::domain::Window commands{std::chrono::seconds(5)};
        TimePoint lastReport{};
        TimePoint lastHeal{};
    };

    /// One strike a second at most: a single glitch is seen in many updates.
    void caught(IPlayer& player, const std::string& kind, const std::string& detail, TimePoint now,
                bool counts = true);

    PlayerTasks& tasks_;
    rp::infrastructure::AdminGateway& admin_;
    std::unordered_map<int, Seen> seen_;
    std::function<bool(IPlayer&, int, TimePoint)> allowed_;
    std::function<void(IPlayer&)> restore_;
};

}  // namespace rp::features
