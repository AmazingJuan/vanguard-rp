#pragma once

#include <charconv>
#include <optional>
#include <string_view>

namespace rp::domain {

enum class MoneyAction { Balance, Pay, Grant };

struct MoneyCommand {
    MoneyAction action;
    int targetId = -1;       // -1: the command was written wrong
    long long amount = 0;
};

/// A whole, positive amount as typed in a box. Spaces around it are allowed.
inline std::optional<long long> parseAmount(std::string_view text) {
    while (!text.empty() && text.front() == ' ') text.remove_prefix(1);
    while (!text.empty() && text.back() == ' ') text.remove_suffix(1);
    long long value = 0;
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end || value <= 0) return std::nullopt;
    return value;
}

/// "/dinero", "/pagar id cantidad" and "/dardinero id cantidad". Syntax only:
/// limits and permissions belong to the backend.
inline std::optional<MoneyCommand> parseMoneyCommand(std::string_view input) {
    auto next = [&input] {
        while (!input.empty() && input.front() == ' ') input.remove_prefix(1);
        const auto word = input.substr(0, input.find(' '));
        input.remove_prefix(word.size());
        return word;
    };
    auto number = [](std::string_view word, auto fallback) {
        auto value = fallback;
        const auto end = word.data() + word.size();
        const auto result = std::from_chars(word.data(), end, value);
        return result.ec == std::errc{} && result.ptr == end && value >= 0 ? value : fallback;
    };

    const auto name = next();
    if (name == "/dinero") return MoneyCommand{MoneyAction::Balance};
    MoneyCommand command{};
    if (name == "/pagar") command.action = MoneyAction::Pay;
    else if (name == "/dardinero") command.action = MoneyAction::Grant;
    else return std::nullopt;

    command.targetId = number(next(), -1);
    command.amount = number(next(), -1LL);
    if (command.amount < 0) command.targetId = -1;
    return command;
}

}  // namespace rp::domain
