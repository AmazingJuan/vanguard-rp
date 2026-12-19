#pragma once

#include <sdk.hpp>

#include <Server/Components/TextDraws/textdraws.hpp>

#include <cstdint>
#include <string>
#include <string_view>

#include "domain/hud_text.hpp"
#include "domain/layout.hpp"

/// The three shapes every screen element is made of. Each returns the id of the
/// text draw, or -1. Draws created later are painted on top.
namespace rp::features::draw {

using rp::domain::Rect;

inline Colour rgba(std::uint32_t value) { return Colour::FromRGBA(value); }

/// Accents removed, keeping "~n~" line breaks.
std::string screenText(std::string_view text);
int finish(IPlayerTextDraw* created);
int box(IPlayerTextDrawData& draws, Rect at, std::uint32_t colour, bool clickable = false);
int text(IPlayerTextDrawData& draws, Vector2 at, std::string_view utf8, float size, std::uint32_t colour,
         TextDrawAlignmentTypes alignment = TextDrawAlignment_Left);

/// A turning-table view of a game model. `zoom` above 1 shows it from further away (for buildings).
int model(IPlayerTextDrawData& draws, Rect at, int modelId, std::uint32_t background, bool clickable,
          float zoom = 1.0f, int colour = 1);

}  // namespace rp::features::draw
