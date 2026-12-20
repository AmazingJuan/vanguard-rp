#include "features/item_grid.hpp"

#include <Server/Components/TextDraws/textdraws.hpp>

namespace rp::features {

void itemGrid(Panels::Canvas& canvas, Vector2 origin, const std::vector<rp::domain::Item>& items,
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
        canvas.box({cell.x, cell.y, cell.w, 2.0f}, picked ? theme::kGold : 0);  // always there: the window keeps its shape
        canvas.text({cell.x + cell.w / 2.0f, cell.y + cell.h - 11.0f}, theme::fit(item.name, 16), 0.9f,
                    theme::kText, TextDrawAlignment_Center);
        canvas.text({cell.x + cell.w - 4.0f, cell.y + 3.0f}, caption(item), 1.0f, theme::kGold,
                    TextDrawAlignment_Right);
    }
}

}  // namespace rp::features
