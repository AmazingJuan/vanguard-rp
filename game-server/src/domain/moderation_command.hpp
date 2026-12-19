#pragma once

#include <charconv>
#include <optional>
#include <string_view>

namespace rp::domain {

enum class ModerationAction { Report, Reports, Watch, Unwatch, Watchlist, History, Ban, Unban, Rank, Bug, Bugs, Rules };

struct ModerationCommand {
    ModerationAction action;
    int number = -1;        // player id to report, ban hours or rank
    std::string_view name;  // account or character name
    std::string_view reason;
    bool complete = false;  // false when something is missing
};

/// "/reportar id motivo", "/reportes", "/vigilar nombre motivo", "/novigilar nombre",
/// "/vigilados", "/historial nombre", "/bannick nombre horas motivo", "/desban nombre",
/// "/rango nombre nivel", "/bug texto", "/bugs", "/reglas". Only syntax: who may do what is decided by the backend.
inline std::optional<ModerationCommand> parseModerationCommand(std::string_view input) {
    auto next = [&input] {
        while (!input.empty() && input.front() == ' ') input.remove_prefix(1);
        const auto word = input.substr(0, input.find(' '));
        input.remove_prefix(word.size());
        return word;
    };
    auto number = [](std::string_view word) {
        int value = -1;
        const auto end = word.data() + word.size();
        const auto result = std::from_chars(word.data(), end, value);
        return result.ec == std::errc{} && result.ptr == end && value >= 0 ? value : -1;
    };
    auto rest = [&input] {
        while (!input.empty() && input.front() == ' ') input.remove_prefix(1);
        return input;
    };

    using A = ModerationAction;
    const auto word = next();
    ModerationCommand c{};
    if (word == "/reportar") {
        c.action = A::Report;
        c.number = number(next());
        c.reason = rest();
        c.complete = c.number >= 0 && !c.reason.empty();
    } else if (word == "/reportes" || word == "/vigilados") {
        c.action = word == "/reportes" ? A::Reports : A::Watchlist;
        c.complete = true;
    } else if (word == "/bug") {
        c.action = A::Bug;
        c.reason = rest();
        c.complete = !c.reason.empty();
    } else if (word == "/bugs" || word == "/reglas") {
        c.action = word == "/bugs" ? A::Bugs : A::Rules;
        c.complete = true;
    } else if (word == "/vigilar") {
        c.action = A::Watch;
        c.name = next();
        c.reason = rest();
        c.complete = !c.name.empty() && !c.reason.empty();
    } else if (word == "/novigilar" || word == "/historial" || word == "/desban") {
        c.action = word == "/novigilar" ? A::Unwatch : word == "/historial" ? A::History : A::Unban;
        c.name = next();
        c.complete = !c.name.empty();
    } else if (word == "/bannick") {
        c.action = A::Ban;
        c.name = next();
        c.number = number(next());
        c.reason = rest();
        c.complete = !c.name.empty() && c.number > 0 && !c.reason.empty();
    } else if (word == "/rango") {
        c.action = A::Rank;
        c.name = next();
        c.number = number(next());
        c.complete = !c.name.empty() && c.number >= 0;
    } else {
        return std::nullopt;
    }
    return c;
}

}  // namespace rp::domain
