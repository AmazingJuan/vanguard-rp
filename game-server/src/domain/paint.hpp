#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "domain/layout.hpp"

/// What a window is made of, before it is on screen: comparing two paintings says what really changed.
namespace rp::domain {

struct Piece {
    enum class Kind { Box, Text, Model };

    Kind kind = Kind::Box;
    Rect at{};
    std::uint32_t colour = 0;  // of a model, its background
    bool clickable = false;
    std::string text;
    float size = 0.0f;
    int alignment = 0;
    int model = 0;
    float zoom = 1.0f;
    int modelColour = 1;
};

/// Whether one painting can become the other piece by piece, without making or taking away any.
/// Clicks only change what they do, not which pieces take them.
inline bool sameLayout(const std::vector<Piece>& a, const std::vector<Piece>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        const Piece &x = a[i], &y = b[i];
        if (x.kind != y.kind || x.clickable != y.clickable || x.size != y.size || x.alignment != y.alignment ||
            x.at.w != y.at.w || x.at.h != y.at.h) {
            return false;
        }
    }
    return true;
}

/// Whether it looks different apart from its text.
inline bool looksChanged(const Piece& a, const Piece& b) {
    return a.at.x != b.at.x || a.at.y != b.at.y || a.colour != b.colour || a.model != b.model || a.zoom != b.zoom || a.modelColour != b.modelColour;
}

}  // namespace rp::domain
