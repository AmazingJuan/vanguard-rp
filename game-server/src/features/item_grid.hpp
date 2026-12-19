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
void itemGrid(Panels::Canvas& canvas, Vector2 origin, const std::vector<rp::domain::Item>& items,
              int chosen, const std::function<std::string(const rp::domain::Item&)>& caption,
              const std::function<Click(int)>& onPick);

}  // namespace rp::features
