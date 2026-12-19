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
inline std::string screenText(std::string_view text) {
    std::string out;
    for (std::size_t from = 0;;) {
        const std::size_t at = text.find("~n~", from);
        out += rp::domain::plainText(text.substr(from, at - from));
        if (at == std::string_view::npos) break;
        out += "~n~";
        from = at + 3;
    }
    return out.empty() ? "_" : out;
}

inline int finish(IPlayerTextDraw* created) {
    if (!created) return -1;
    created->show();
    return created->getID();
}

inline int box(IPlayerTextDrawData& draws, Rect at, std::uint32_t colour, bool clickable = false) {
    IPlayerTextDraw* d = draws.create({at.x, at.y}, "LD_SPAC:white");
    if (!d) return -1;
    d->setStyle(TextDrawStyle_Sprite).setTextSize({at.w, at.h}).setColour(rgba(colour)).setSelectable(clickable);
    return finish(d);
}

inline int text(IPlayerTextDrawData& draws, Vector2 at, std::string_view utf8, float size, std::uint32_t colour,
                TextDrawAlignmentTypes alignment = TextDrawAlignment_Left) {
    const std::string plain = screenText(utf8);
    IPlayerTextDraw* d = draws.create(at, StringView(plain.data(), plain.size()));
    if (!d) return -1;
    d->setStyle(TextDrawStyle_1)
        .setLetterSize({size * 0.21f, size})
        .setAlignment(alignment)
        .setColour(rgba(colour))
        .setOutline(0)
        .setShadow(0);
    if (alignment == TextDrawAlignment_Center) d->setTextSize({0.0f, 400.0f});
    else d->setTextSize({alignment == TextDrawAlignment_Right ? 0.0f : 640.0f, 10.0f});
    return finish(d);
}

/// A turning-table view of a game model. `zoom` above 1 shows it from further away (for buildings).
inline int model(IPlayerTextDrawData& draws, Rect at, int modelId, std::uint32_t background, bool clickable,
                 float zoom = 1.0f, int colour = 1) {
    IPlayerTextDraw* d = draws.create({at.x, at.y}, modelId);
    if (!d) return -1;
    d->setTextSize({at.w, at.h})
        .setPreviewModel(modelId)
        .setPreviewRotation({-18.0f, 0.0f, 35.0f})
        .setPreviewVehicleColour(colour, colour)  // unset, the client picks a random one each time
        .setPreviewZoom(zoom)
        .setColour(Colour::White())
        .setBackgroundColour(rgba(background))
        .setSelectable(clickable);
    return finish(d);
}

}  // namespace rp::features::draw
