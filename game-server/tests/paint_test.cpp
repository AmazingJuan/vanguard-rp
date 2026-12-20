#include <gtest/gtest.h>

#include "domain/paint.hpp"

using namespace rp::domain;

namespace {

Piece label(const std::string& text) {
    Piece p;
    p.kind = Piece::Kind::Text;
    p.at = {10, 10, 0, 0};
    p.size = 1.0f;
    p.text = text;
    return p;
}

}  // namespace

TEST(Paint, AnotherNumberOrColourIsTheSameWindow) {
    Piece before = label("8 / 10"), after = label("7 / 10");
    EXPECT_TRUE(sameLayout({before}, {after}));
    EXPECT_FALSE(looksChanged(before, after));
    after.colour = 0xFF;
    EXPECT_TRUE(sameLayout({before}, {after}));
    EXPECT_TRUE(looksChanged(before, after));
}

TEST(Paint, SomethingMoreOrOfAnotherSizeIsAnotherWindow) {
    const Piece one = label("a");
    Piece moved = one, button = one, wider = one;
    moved.at.x += 1;
    wider.at.w += 1;
    button.clickable = true;
    EXPECT_FALSE(sameLayout({one}, {one, one}));
    EXPECT_TRUE(sameLayout({one}, {moved})) << "the mark of the chosen card only moves";
    EXPECT_TRUE(looksChanged(one, moved));
    EXPECT_FALSE(sameLayout({one}, {wider}));
    EXPECT_FALSE(sameLayout({one}, {button}));
}
