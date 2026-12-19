#include "features/telemetry.hpp"

#include "features/player_tasks.hpp"
#include "infrastructure/rpc.hpp"

namespace rp::features {

Telemetry::Telemetry(PlayerTasks& tasks, const rp::infrastructure::Rpc& rpc)
    : tasks_(tasks), rpc_(rpc), stub_(rp::ops::OpsService::NewStub(rpc.channel())) {}

void Telemetry::onTick(TimePoint now) {
    if (lastTick_ == TimePoint{}) {
        lastTick_ = lastSent_ = now;
        return;
    }
    const float gap = std::chrono::duration<float, std::milli>(now - lastTick_).count();
    lastTick_ = now;
    longest_ = std::max(longest_, gap);
    total_ += gap;
    ++ticks_;
    if (now - lastSent_ < std::chrono::seconds(30)) return;
    lastSent_ = now;

    rp::ops::HealthReport report;
    report.set_server_id(rpc_.serverId());
    report.set_players(static_cast<int>(tasks_.core.getPlayers().players().size()));
    report.set_tick_avg_ms(total_ / static_cast<float>(ticks_));
    report.set_tick_max_ms(longest_);
    report.set_backend_errors(tasks_.takeErrors());
    longest_ = total_ = 0;
    ticks_ = 0;
    tasks_.io.dispatch(
        [this, report] {
            rp::ops::HealthAck ack;
            rpc_.call(*stub_, &rp::ops::OpsService::Stub::ReportHealth, report, ack);
        },
        [] {});
}

}  // namespace rp::features
