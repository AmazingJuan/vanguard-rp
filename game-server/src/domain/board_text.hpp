#pragma once

#include <sstream>
#include <string>
#include <vector>

#include "domain/theme.hpp"

namespace rp::domain {

/// What each text of the board holds before it is cut at its place; the layout test
/// measures the real ones against these and against the width of each place.
namespace board {
inline constexpr std::size_t kNameChars = 13;
inline constexpr std::size_t kTitleChars = 24;
inline constexpr std::size_t kStepChars = 33;
inline constexpr std::size_t kProposalChars = 42;
inline constexpr std::size_t kSpeechChars = 70;  // a line of what a neighbour says in the conversation
inline constexpr std::size_t kSpeechLines = 7;
}  // namespace board

inline std::string money(long long amount) { return "$" + std::to_string(amount); }

/// "Racha de 3 días  +20 %", or nothing without a streak.
inline std::string streakText(int days, int percent) {
    if (days <= 0) return "";
    std::string text = "Racha de " + std::to_string(days) + (days == 1 ? " día" : " días");
    if (percent > 0) text += "  +" + std::to_string(percent) + " %";
    return text;
}

/// "Paso 2 de 3".
inline std::string stepText(int index, int steps) {
    return "Paso " + std::to_string(index + 1) + " de " + std::to_string(steps);
}

/// The weather as the board says it: "Lluvia" or "Lluvia, luego Despejado".
inline std::string skyText(const std::string& now, const std::string& next) {
    return next.empty() ? now : now + ", luego " + next;
}

/// What each of the weekly goal's numbers says, at the size of its place.
inline std::string goalProgress(int city, int target) { return std::to_string(city) + " de " + std::to_string(target); }

/// "320 m  ~$85", or just the pay when the distance is not known.
inline std::string proposalMeta(int metres, long long pay) {
    std::string text = metres > 0 ? (metres >= 1000 ? std::to_string(metres / 1000) + "," + std::to_string(metres % 1000 / 100) + " km"
                                                    : std::to_string(metres) + " m")
                                  : "";
    if (pay > 0) text += (text.empty() ? "" : "  ") + std::string("~") + money(pay);
    return text;
}

/// A line of the plain version of an errand.
inline std::string errandRow(const std::string& neighbour, const std::string& title, const std::string& step, int percent,
                             long long pay, bool paid) {
    if (paid) return neighbour + ": " + title + "  (cobrado " + money(pay) + ")";
    return neighbour + ": " + title + "  " + step + "  " + std::to_string(percent) + "%  " + money(pay);
}

/// A long speech in lines the chat can hold, cut between words. `first` leaves room for a prefix.
inline std::vector<std::string> wrap(const std::string& text, std::size_t width, std::size_t first = 0) {
    std::vector<std::string> lines;
    std::string line;
    std::size_t limit = width > first ? width - first : width;
    std::istringstream words(text);
    for (std::string word; words >> word;) {
        // Counted in characters, not bytes: UTF-8 continuation bytes do not add width.
        std::size_t shown = 0;
        for (char c : line) shown += (static_cast<unsigned char>(c) & 0xC0) != 0x80;
        std::size_t add = 1;
        for (char c : word) add += (static_cast<unsigned char>(c) & 0xC0) != 0x80;
        if (!line.empty() && shown + add > limit) {
            lines.push_back(line);
            line.clear();
            limit = width;
        }
        line += (line.empty() ? "" : " ") + word;
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

}  // namespace rp::domain
