#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "domain/board_text.hpp"
#include "domain/layout.hpp"
#include "domain/theme.hpp"

namespace rp::domain {

/// Mirror of rp.common.NoteKind.
enum class NoteKind { Info = 0, Money = 1, Errand = 2, Level = 3, Problem = 4 };

struct Card {
    NoteKind kind = NoteKind::Info;
    std::string title;
    std::string text;
};

inline std::uint32_t accentOf(NoteKind kind) {
    switch (kind) {
        case NoteKind::Money: return theme::kGood;
        case NoteKind::Errand: return theme::kGold;
        case NoteKind::Level: return theme::kGold;
        case NoteKind::Problem: return theme::kDanger;
        default: return theme::kMuted;
    }
}

/// The game's own sound ids, the ones the SA-MP documentation lists for
/// PlayerPlaySound. They were not heard on a client: see docs/beta.md.
inline int soundOf(NoteKind kind) {
    switch (kind) {
        case NoteKind::Money: return 1057;
        case NoteKind::Errand: return 1058;
        case NoteKind::Level: return 1083;
        case NoteKind::Problem: return 1055;
        default: return 1054;
    }
}

/// A card holds a heading and two lines of text, as many characters as fit its width.
inline constexpr float kCardTitleSize = 0.95f;
inline constexpr float kCardTextSize = 0.8f;
inline constexpr std::size_t kCardTitleChars = 28;
inline constexpr std::size_t kCardLineChars = 35;
inline constexpr std::size_t kCardLines = 2;

/// The text of a card in its lines, cut between words. Only a text longer than both lines is cut.
inline std::vector<std::string> cardLines(const std::string& text) {
    std::vector<std::string> lines = wrap(text, kCardLineChars);
    if (lines.size() > kCardLines) {
        std::string rest;
        for (std::size_t i = kCardLines - 1; i < lines.size(); ++i) rest += (rest.empty() ? "" : " ") + lines[i];
        lines.resize(kCardLines - 1);
        lines.push_back(theme::fit(rest, kCardLineChars));
    }
    return lines;
}

inline constexpr int kCardMillis = 5000;
inline constexpr int kStepMillis = 90;
inline constexpr int kQueueLimit = 8;

/// How far to the right a card still is on each step of coming in: the last one is home.
inline float enterShift(int step) {
    constexpr std::array<float, 4> shifts{20.0f, 9.0f, 3.0f, 0.0f};
    return shifts[static_cast<std::size_t>(std::clamp(step, 0, 3))];
}

/// The cards on a screen: up to three at once, the rest wait in turn. Time is
/// given in milliseconds; nothing here knows the game.
class FeedQueue {
public:
    struct Shown {
        Card card;
        long long since = 0;
    };

    /// Level ups jump the queue; a full queue drops its oldest plain card.
    void push(Card card) {
        if (card.kind == NoteKind::Level) {
            waiting_.push_front(std::move(card));
        } else {
            waiting_.push_back(std::move(card));
        }
        while (static_cast<int>(waiting_.size()) > kQueueLimit) waiting_.erase(waiting_.begin() + (waiting_.front().kind == NoteKind::Level ? 1 : 0));
    }

    /// Moves time on: removes what has had its time and brings in what waits.
    /// Returns whether the set of cards on screen changed.
    bool tick(long long now) {
        bool changed = false;
        for (std::size_t i = 0; i < shown_.size();) {
            if (now - shown_[i].since >= kCardMillis) {
                shown_.erase(shown_.begin() + static_cast<std::ptrdiff_t>(i));
                changed = true;
            } else {
                ++i;
            }
        }
        while (shown_.size() < screen::kMaxCards && !waiting_.empty()) {
            shown_.push_back({std::move(waiting_.front()), now});
            waiting_.pop_front();
            changed = true;
        }
        return changed;
    }

    const std::deque<Shown>& shown() const { return shown_; }
    std::size_t waiting() const { return waiting_.size(); }
    bool idle() const { return shown_.empty() && waiting_.empty(); }

    /// The step of coming in a card is on: 0, 1, 2 and 3 (settled).
    static int stepOf(const Shown& card, long long now) {
        return static_cast<int>(std::min<long long>(3, std::max<long long>(0, (now - card.since) / kStepMillis)));
    }

    /// Whether any card is still on its way in.
    bool moving(long long now) const {
        return std::any_of(shown_.begin(), shown_.end(), [now](const Shown& s) { return stepOf(s, now) < 3; });
    }

    void clear() {
        shown_.clear();
        waiting_.clear();
    }

private:
    std::deque<Shown> shown_;
    std::deque<Card> waiting_;
};

/// The experience bar: how wide the fill is on each of its steps, from where it
/// was to where it is. A level up fills it first (the caller shows the new level after).
inline int barFill(int from, int to, int step) {
    constexpr int kSteps = 4;
    return from + (to - from) * std::clamp(step, 0, kSteps) / kSteps;
}

}  // namespace rp::domain
