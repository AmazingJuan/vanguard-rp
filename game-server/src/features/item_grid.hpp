#pragma once

#include <sdk.hpp>

#include <functional>
#include <string>
#include <vector>

#include "domain/item.hpp"
#include "domain/layout.hpp"
#include "domain/theme.hpp"
#include "features/panels.hpp"

namespace rp::features {

inline constexpr std::size_t kGridSlots = 8;

/// Two rows of four cards, each with the thing itself on a turning table.
/// `caption` is the small gold text in the corner: how many, or how much.
inline void itemGrid(Panels::Canvas& canvas, Vector2 origin, const std::vector<rp::domain::Item>& items,
                     int chosen, const std::function<std::string(const rp::domain::Item&)>& caption,
                     const std::function<Click(int)>& onPick) {
    namespace theme = rp::domain::theme;
    constexpr rp::domain::Rect size{0.0f, 0.0f, 76.0f, 62.0f};
    for (std::size_t i = 0; i < kGridSlots; ++i) {
        const auto cell = rp::domain::gridCell({origin.x, origin.y, size.w, size.h}, i, 4, 6.0f);
        const bool picked = static_cast<int>(i) == chosen;
        const auto background = picked ? theme::kCardChosen : theme::kCard;
        if (i >= items.size()) {
            canvas.box(cell, theme::kCard);
            continue;
        }
        const auto& item = items[i];
        canvas.model(cell, item.model, background, item.name + "  " + caption(item), onPick(static_cast<int>(i)),
                     item.zoom, item.colour);
        canvas.box({cell.x, cell.y + cell.h - 13.0f, cell.w, 13.0f}, theme::kPanel);
        if (picked) canvas.box({cell.x, cell.y, cell.w, 2.0f}, theme::kGold);
        canvas.text({cell.x + cell.w / 2.0f, cell.y + cell.h - 11.0f}, theme::fit(item.name, 16), 0.9f,
                    theme::kText, TextDrawAlignment_Center);
        canvas.text({cell.x + cell.w - 4.0f, cell.y + 3.0f}, caption(item), 1.0f, theme::kGold,
                    TextDrawAlignment_Right);
    }
}

}  // namespace rp::features
