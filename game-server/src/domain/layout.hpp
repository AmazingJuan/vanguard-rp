#pragma once

#include <algorithm>
#include <cstddef>

namespace rp::domain {

/// Screen units: the game draws on a 640 x 448 canvas.
struct Rect {
    float x, y, w, h;
};

/// The cell of a grid filled left to right, top to bottom.
inline Rect gridCell(Rect first, std::size_t index, std::size_t columns, float gap) {
    const auto column = static_cast<float>(index % columns);
    const auto row = static_cast<float>(index / columns);
    return {first.x + column * (first.w + gap), first.y + row * (first.h + gap), first.w, first.h};
}

/// Which items a page shows: [from, to).
struct Page {
    std::size_t number, count, from, to;
};

inline Page pageOf(std::size_t items, std::size_t perPage, std::size_t wanted) {
    const std::size_t count = items == 0 ? 1 : (items + perPage - 1) / perPage;
    const std::size_t number = std::min(wanted, count - 1);
    return {number, count, number * perPage, std::min(items, (number + 1) * perPage)};
}

}  // namespace rp::domain
