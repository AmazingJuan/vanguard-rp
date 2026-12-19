#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace rp::domain {

/// How hard a skill test is. `speed` 1-10 is how fast the zone moves, `zone` its width in
/// percent of the bar, `fatigueMs` the time inside it that wins and `limitMs` when it is lost.
struct SkillParams {
    int fatigueMs = 3000;
    int speed = 3;
    int zone = 25;
    int limitMs = 12000;
};

/// A marker that rises while the key is held and falls when it is let go, and a zone that
/// wanders along the bar. Stay inside the zone long enough to win; run out of time and lose.
/// Positions go from 0 (bottom) to 1 (top). Deterministic for a given seed and the same steps.
class Skill {
public:
    enum class State { Running, Won, Lost };

    static constexpr int kStepMs = 10;
    static constexpr float kPull = 2.6f;     // acceleration while held, bar lengths per s²
    static constexpr float kGravity = 2.2f;  // and while released
    static constexpr float kMaxSpeed = 1.2f; // bar lengths per s

    Skill(SkillParams params, std::uint32_t seed) : params_(sane(params)), rng_(seed ? seed : 1u) {
        width_ = static_cast<float>(params_.zone) / 100.0f;
        centre_ = 0.5f;
        marker_ = 0.0f;
        target_ = pickTarget();
    }

    /// Moves the world `elapsedMs` forward with the key held or not. Ignored once it is over.
    void advance(int elapsedMs, bool held) {
        pending_ += std::max(elapsedMs, 0);
        while (state_ == State::Running && pending_ >= kStepMs) {
            pending_ -= kStepMs;
            step(held);
        }
    }

    State state() const { return state_; }
    bool over() const { return state_ != State::Running; }
    float marker() const { return marker_; }
    float zoneLow() const { return centre_ - width_ / 2.0f; }
    float zoneHigh() const { return centre_ + width_ / 2.0f; }
    bool inside() const { return marker_ >= zoneLow() && marker_ <= zoneHigh(); }
    int insideMs() const { return insideMs_; }
    /// How long it has lasted: what the backend is told as the time held on.
    int elapsedMs() const { return elapsedMs_; }
    /// How close it is to winning, 0 to 1.
    float progress() const {
        return std::min(1.0f, static_cast<float>(insideMs_) / static_cast<float>(params_.fatigueMs));
    }
    const SkillParams& params() const { return params_; }

private:
    static SkillParams sane(SkillParams p) {
        p.fatigueMs = std::max(p.fatigueMs, 500);
        p.speed = std::clamp(p.speed, 1, 10);
        p.zone = std::clamp(p.zone, 5, 90);
        p.limitMs = std::max(p.limitMs, p.fatigueMs + 500);
        return p;
    }

    float random01() {  // xorshift32: the same on every platform
        rng_ ^= rng_ << 13;
        rng_ ^= rng_ >> 17;
        rng_ ^= rng_ << 5;
        return static_cast<float>(rng_ & 0xFFFFu) / 65535.0f;
    }

    float pickTarget() { return width_ / 2.0f + random01() * (1.0f - width_); }

    void step(bool held) {
        constexpr float dt = kStepMs / 1000.0f;
        speed_ = std::clamp(speed_ + (held ? kPull : -kGravity) * dt, -kMaxSpeed, kMaxSpeed);
        marker_ += speed_ * dt;
        if (marker_ <= 0.0f || marker_ >= 1.0f) {
            marker_ = std::clamp(marker_, 0.0f, 1.0f);
            speed_ = 0.0f;
        }
        const float reach = static_cast<float>(params_.speed) * 0.06f * dt;
        if (std::abs(target_ - centre_) <= reach) {
            centre_ = target_;
            target_ = pickTarget();
        } else {
            centre_ += target_ > centre_ ? reach : -reach;
        }
        elapsedMs_ += kStepMs;
        if (inside()) insideMs_ += kStepMs;
        if (insideMs_ >= params_.fatigueMs) state_ = State::Won;
        else if (elapsedMs_ >= params_.limitMs) state_ = State::Lost;
    }

    SkillParams params_;
    std::uint32_t rng_;
    float width_ = 0.25f, centre_ = 0.5f, target_ = 0.5f, marker_ = 0.0f, speed_ = 0.0f;
    int pending_ = 0, insideMs_ = 0, elapsedMs_ = 0;
    State state_ = State::Running;
};

}  // namespace rp::domain
