#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

/// The look of Vanguard RP: deep blue and gold. Colours are 0xRRGGBBAA.
namespace rp::domain::theme {

inline constexpr std::uint32_t kPanel = 0x0E131CF2;
inline constexpr std::uint32_t kCard = 0x1C2434FF;
inline constexpr std::uint32_t kCardChosen = 0x34425CFF;
inline constexpr std::uint32_t kGold = 0xF2B134FF;
inline constexpr std::uint32_t kText = 0xF4F1EAFF;
inline constexpr std::uint32_t kMuted = 0x97A2B6FF;
inline constexpr std::uint32_t kDanger = 0xE5645AFF;
inline constexpr std::uint32_t kGood = 0x5CC98AFF;

// The same colours as inline codes for chat, dialogs and floating texts.
inline constexpr std::string_view kTagGold = "{F2B134}";
inline constexpr std::string_view kTagText = "{F4F1EA}";
inline constexpr std::string_view kTagMuted = "{97A2B6}";

/// Cuts a UTF-8 text to `max` characters, marking that something is missing.
inline std::string fit(std::string_view text, std::size_t max) {
    std::size_t characters = 0, cut = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if ((static_cast<unsigned char>(text[i]) & 0xC0) == 0x80) continue;
        if (characters == max - 2) cut = i;
        if (++characters > max) return std::string(text.substr(0, cut)) + "..";
    }
    return std::string(text);
}

}  // namespace rp::domain::theme
