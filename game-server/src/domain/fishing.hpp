#pragma once

#include <chrono>
#include <string>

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

/// What the card of a landed fish says.
struct CatchCard {
    std::string title;
    std::string text;
    bool best = false;
};

inline CatchCard catchCard(const std::string& species, int weightG, const std::string& size, bool personalBest,
                           bool cityRecord) {
    const int tenths = (weightG + 50) / 100;  // kilograms with one decimal
    const std::string kilos = std::to_string(tenths / 10) + "," + std::to_string(tenths % 10) + " kg";
    CatchCard card;
    card.best = personalBest || cityRecord;
    card.title = cityRecord ? "¡Récord de la ciudad!" : personalBest ? "¡Récord personal!" : "Pesca";
    card.text = species + ": " + kilos + (size.empty() ? "" : ", " + size);
    return card;
}

}  // namespace rp::domain
