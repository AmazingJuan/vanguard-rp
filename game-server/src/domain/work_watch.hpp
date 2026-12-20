#pragma once

#include <cstdint>
#include <string>

namespace rp::domain {

/// Where a crew is in its job. Getting paid or giving up ends it from outside; everything that
/// can go wrong by itself ends here, in Cancelled, and nothing leaves that state.
///
///   OnRoute -> Returning          the backend says the next stop is the centre
///   OnRoute, Returning <-> Abandoned   nobody is with the vehicle, or somebody came back
///   any -> Cancelled              the countdown ran out, the vehicle is gone, or no stop in too long
enum class WorkPhase { OnRoute, Returning, Abandoned, Cancelled };
enum class WorkEnd { None, Abandoned, Wrecked, Idle };

class WorkWatch {
public:
    static constexpr std::int64_t kAwayMs = 120'000;
    // Must match RUN_MINUTES in the backend, which refuses the stop from then on.
    static constexpr std::int64_t kIdleMs = 15 * 60'000;

    struct Seen {
        bool vehicle = true;   // it exists and is not wrecked
        bool attended = true;  // someone of the crew is with it
        int stop = 0;
        bool returning = false;
    };

    WorkPhase look(const Seen& seen, std::int64_t nowMs) {
        if (phase_ == WorkPhase::Cancelled) return phase_;
        if (seen.stop != stop_) {
            stop_ = seen.stop;
            stopSince_ = nowMs;
        }
        if (!seen.vehicle) return cancel(WorkEnd::Wrecked);
        if (nowMs - stopSince_ >= kIdleMs) return cancel(WorkEnd::Idle);
        if (seen.attended) return phase_ = seen.returning ? WorkPhase::Returning : WorkPhase::OnRoute;
        if (phase_ != WorkPhase::Abandoned) awaySince_ = nowMs;
        if (nowMs - awaySince_ >= kAwayMs) return cancel(WorkEnd::Abandoned);
        return phase_ = WorkPhase::Abandoned;
    }

    WorkPhase phase() const { return phase_; }
    WorkEnd why() const { return why_; }

    /// What is left to come back, rounded up. Only while Abandoned.
    int secondsLeft(std::int64_t nowMs) const {
        return static_cast<int>((kAwayMs - (nowMs - awaySince_) + 999) / 1000);
    }

private:
    WorkPhase cancel(WorkEnd why) {
        why_ = why;
        return phase_ = WorkPhase::Cancelled;
    }

    WorkPhase phase_ = WorkPhase::OnRoute;
    WorkEnd why_ = WorkEnd::None;
    int stop_ = -1;
    std::int64_t stopSince_ = 0, awaySince_ = 0;
};

/// "1:05"
inline std::string countdownText(int seconds) {
    if (seconds < 0) seconds = 0;
    const int rest = seconds % 60;
    return std::to_string(seconds / 60) + (rest < 10 ? ":0" : ":") + std::to_string(rest);
}

inline std::string endText(WorkEnd why) {
    switch (why) {
        case WorkEnd::Abandoned: return "Dejaste el vehículo tirado: el trabajo se canceló.";
        case WorkEnd::Wrecked: return "El vehículo quedó destruido: el trabajo se canceló.";
        case WorkEnd::Idle: return "Tardaste demasiado: el trabajo se canceló.";
        case WorkEnd::None: break;
    }
    return "El trabajo se canceló.";
}

}  // namespace rp::domain
