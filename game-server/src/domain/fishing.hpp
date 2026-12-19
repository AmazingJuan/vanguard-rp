#pragma once

#include <chrono>

namespace rp::domain {

/// One cast: wait, then react quickly when something bites.
class Cast {
public:
    using Clock = std::chrono::steady_clock;
    static constexpr std::chrono::milliseconds kWindow{1500};

    enum class Step { Waiting, Bite, Lost };

    Cast() = default;
    Cast(Clock::time_point now, std::chrono::milliseconds wait) : biteAt_(now + wait) {}

    /// Where the cast stands at `now`.
    Step at(Clock::time_point now) const {
        if (now < biteAt_) return Step::Waiting;
        return now <= biteAt_ + kWindow ? Step::Bite : Step::Lost;
    }

private:
    Clock::time_point biteAt_{};
};

}  // namespace rp::domain
