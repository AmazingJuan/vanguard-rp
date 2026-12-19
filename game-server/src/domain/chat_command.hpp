#pragma once

#include <chrono>
#include <optional>
#include <string_view>

#include "domain/systems/chat_system.hpp"

namespace rp::domain {

struct ChatLine {
    ChatType type;
    std::string_view text;
    float radius;
};

inline constexpr float kShoutRadius = 35.0f;
inline constexpr float kWhisperRadius = 4.0f;

/// Understands "/me x", "/do x", "/b x", "/g x" and "/s x".
/// Anything else is not a chat command; an empty text means wrong usage.
inline std::optional<ChatLine> parseChatCommand(std::string_view input) {
    const auto space = input.find(' ');
    const auto command = input.substr(0, space);
    auto text = space == std::string_view::npos ? std::string_view{} : input.substr(space + 1);
    while (!text.empty() && text.front() == ' ') text.remove_prefix(1);

    const float normal = ChatSystem::kDefaultRadius;
    if (command == "/me") return ChatLine{ChatType::Me, text, normal};
    if (command == "/do") return ChatLine{ChatType::Do, text, normal};
    if (command == "/b") return ChatLine{ChatType::OocLocal, text, normal};
    if (command == "/g") return ChatLine{ChatType::Shout, text, kShoutRadius};
    if (command == "/s") return ChatLine{ChatType::Whisper, text, kWhisperRadius};
    return std::nullopt;
}

/// Allows short bursts and then one message per second.
class FloodLimiter {
public:
    using Clock = std::chrono::steady_clock;

    bool allow(Clock::time_point now) {
        if (next_ < now) next_ = now;
        if (next_ - now > std::chrono::seconds(3)) return false;
        next_ += std::chrono::seconds(1);
        return true;
    }

private:
    Clock::time_point next_{};
};

/// At most one automatic line every few seconds; the rest are dropped, never queued.
class ActionGate {
public:
    using Clock = std::chrono::steady_clock;
    static constexpr auto kEvery = std::chrono::seconds(3);

    bool allow(Clock::time_point now) {
        if (used_ && now - last_ < kEvery) return false;
        used_ = true;
        last_ = now;
        return true;
    }

private:
    bool used_ = false;
    Clock::time_point last_{};
};

}  // namespace rp::domain
