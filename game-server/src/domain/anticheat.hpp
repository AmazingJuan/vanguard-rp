#pragma once

#include <chrono>
#include <cmath>
#include <deque>
#include <optional>
#include <utility>

/// What a connection has been given by the server, and what it claims. The client
/// is never believed about going somewhere or getting better on its own.
namespace rp::domain {

struct Point3 {
    float x, y, z;
};

struct Vitals {
    float health, armour;
};

/// Counts events in a sliding window.
class Window {
public:
    using Time = std::chrono::steady_clock::time_point;

    explicit Window(std::chrono::seconds span) : span_(span) {}

    /// Adds one and returns how many there are in the window.
    int add(Time now) {
        while (!hits_.empty() && now - hits_.front() > span_) hits_.pop_front();
        hits_.push_back(now);
        return static_cast<int>(hits_.size());
    }

private:
    std::chrono::seconds span_;
    std::deque<Time> hits_;
};

class Watch {
public:
    using Time = Window::Time;

    static constexpr float kFootSpeed = 30.0f;     // m/s; sprinting is under 10
    static constexpr float kVehicleSpeed = 100.0f;  // m/s, 360 km/h
    static constexpr float kSlack = 20.0f;          // collisions and jitter
    static constexpr std::chrono::seconds kMoveGrace{6};  // interiors take a while to load
    static constexpr std::chrono::seconds kVitalsGrace{3};

    /// The server is about to move them.
    void expectMove(Time now) { movingUntil_ = now + kMoveGrace; }

    /// The server set their health and armour.
    void grant(Vitals v, Time now) {
        vitals_ = v;
        healingUntil_ = now + kVitalsGrace;
    }

    /// Returns where to send them back to when they covered ground impossibly fast.
    /// Falling is not counted: only the distance along the ground.
    std::optional<Point3> moved(Point3 at, bool inVehicle, Time now) {
        if (!last_ || now < movingUntil_) {
            remember(at, inVehicle, now);
            return std::nullopt;
        }
        const float seconds = std::chrono::duration<float>(now - lastAt_).count();
        if (seconds < 1.0f) return std::nullopt;
        // Bailing out keeps the speed of the car for a moment.
        const float speed = inVehicle || lastInVehicle_ ? kVehicleSpeed : kFootSpeed;
        const float dx = at.x - last_->x, dy = at.y - last_->y;
        if (std::sqrt(dx * dx + dy * dy) > speed * seconds + kSlack) {
            const Point3 back = *last_;
            expectMove(now);
            remember(back, false, now);
            return back;
        }
        remember(at, inVehicle, now);
        return std::nullopt;
    }

    /// Returns what they should really have when they claim more than they were given.
    std::optional<Vitals> claims(Vitals v, Time now) {
        if (!vitals_ || now < healingUntil_) return std::nullopt;
        if (v.health > vitals_->health + 1.0f || v.armour > vitals_->armour + 1.0f) {
            const Vitals real{std::fmin(v.health, vitals_->health), std::fmin(v.armour, vitals_->armour)};
            grant(real, now);
            return real;
        }
        vitals_ = v;  // losing is always believed
        return std::nullopt;
    }

private:
    void remember(Point3 at, bool inVehicle, Time now) {
        last_ = at;
        lastAt_ = now;
        lastInVehicle_ = inVehicle;
    }

    std::optional<Point3> last_;
    std::optional<Vitals> vitals_;
    Time lastAt_{}, movingUntil_{}, healingUntil_{};
    bool lastInVehicle_ = false;
};

}  // namespace rp::domain
