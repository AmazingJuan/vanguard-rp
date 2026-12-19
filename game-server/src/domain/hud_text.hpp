#pragma once

#include <string>
#include <string_view>

namespace rp::domain {

/// The game's on-screen fonts have no accents and treat '~' as a colour code.
/// Takes UTF-8 and returns plain ASCII that draws correctly.
inline std::string plainText(std::string_view text) {
    static constexpr std::pair<std::string_view, char> kAccents[] = {
        {"á", 'a'}, {"é", 'e'}, {"í", 'i'}, {"ó", 'o'}, {"ú", 'u'}, {"ü", 'u'}, {"ñ", 'n'},
        {"Á", 'A'}, {"É", 'E'}, {"Í", 'I'}, {"Ó", 'O'}, {"Ú", 'U'}, {"Ü", 'U'}, {"Ñ", 'N'},
        {"¿", 0},   {"¡", 0},
    };
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size();) {
        const auto c = static_cast<unsigned char>(text[i]);
        if (c < 0x80) {
            out.push_back(c == '~' ? '-' : static_cast<char>(c));
            ++i;
            continue;
        }
        bool known = false;
        for (const auto& [accented, plain] : kAccents) {
            if (text.substr(i, accented.size()) == accented) {
                if (plain) out.push_back(plain);
                i += accented.size();
                known = true;
                break;
            }
        }
        if (known) continue;
        ++i;
        while (i < text.size() && (static_cast<unsigned char>(text[i]) & 0xC0) == 0x80) ++i;
        out.push_back('?');
    }
    return out;
}

/// Whether `name` contains what was typed, ignoring accents and capitals.
inline bool matches(std::string_view name, std::string_view typed) {
    const auto fold = [](std::string_view text) {
        std::string out = plainText(text);
        for (char& c : out) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        return out;
    };
    return !typed.empty() && fold(name).find(fold(typed)) != std::string::npos;
}

}  // namespace rp::domain
