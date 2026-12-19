#pragma once

#include <charconv>
#include <optional>
#include <string_view>

namespace rp::domain {

enum class StaffAction { Kick, Ban, Goto, Bring, Suicide, Teleport, Spectate, StopSpectating };

struct AdminCommand {
    StaffAction action;
    int targetId = -1;  // -1 means the command was written wrong
    int hours = 0;
    std::string_view reason;
};

/// "/kick id motivo", "/ban id horas motivo", "/ir id", "/traer id", "/matarme", "/espectar [id]".
/// Only syntax is checked here: who may do what is decided by the backend.
inline std::optional<AdminCommand> parseAdminCommand(std::string_view input) {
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

    const auto name = next();
    AdminCommand command{};
    if (name == "/kick") command.action = StaffAction::Kick;
    else if (name == "/ban") command.action = StaffAction::Ban;
    else if (name == "/ir") command.action = StaffAction::Goto;
    else if (name == "/traer") command.action = StaffAction::Bring;
    else if (name == "/matarme") return AdminCommand{StaffAction::Suicide};
    else if (name == "/espectar") {
        const auto word = next();
        if (word.empty()) return AdminCommand{StaffAction::StopSpectating};
        return AdminCommand{StaffAction::Spectate, number(word)};
    }
    else return std::nullopt;

    command.targetId = number(next());
    if (command.action == StaffAction::Ban) {
        command.hours = number(next());
        if (command.hours < 0) command.targetId = -1;
    }
    while (!input.empty() && input.front() == ' ') input.remove_prefix(1);
    command.reason = input;
    return command;
}

}  // namespace rp::domain
