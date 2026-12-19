#include <gtest/gtest.h>

#include "domain/scenery.hpp"

using rp::domain::Anchor;
using rp::domain::SceneryIndex;
using rp::domain::Viewer;

namespace {
Anchor anchor(float x, float range, int interior = -1, int world = -1) {
    return {{x, 0, 0}, interior, world, range};
}
Viewer at(float x, int interior = 0, int world = 0) { return {{x, 0, 0}, interior, world}; }
using Ids = std::vector<int>;
}  // namespace

TEST(SceneryTest, AppearsInRangeAndDisappearsAWayPastIt) {
    const SceneryIndex index({anchor(0, 40)});
    EXPECT_EQ(rp::domain::sceneryChanges(index, at(41), {}, 10, 10).show, Ids{});
    EXPECT_EQ(rp::domain::sceneryChanges(index, at(39), {}, 10, 10).show, Ids{0});
    EXPECT_EQ(rp::domain::sceneryChanges(index, at(43), {0}, 10, 10).hide, Ids{});
    EXPECT_EQ(rp::domain::sceneryChanges(index, at(45), {0}, 10, 10).hide, Ids{0});
}

TEST(SceneryTest, FindsAcrossCellsNegativeCoordinatesAndFarThings) {
    const SceneryIndex index({anchor(-105, 30), anchor(-250, 300), anchor(1500, 2000), anchor(900, 300)});
    EXPECT_EQ(index.around(at(-90), {}, 10), (Ids{0, 1, 2}));
}

TEST(SceneryTest, StaysInItsInteriorAndWorld) {
    const SceneryIndex index({anchor(0, 50, 0, 0), anchor(1, 50, 3, -1), anchor(2, 50)});
    EXPECT_EQ(index.around(at(0), {}, 10), (Ids{0, 2}));
    EXPECT_EQ(index.around(at(0, 3, 1001), {}, 10), (Ids{1, 2}));
}

TEST(SceneryTest, KeepsTheClosestWithinTheClientLimit) {
    const SceneryIndex index({anchor(30, 100), anchor(10, 100), anchor(20, 100)});
    EXPECT_EQ(index.around(at(0), {}, 2), (Ids{1, 2}));
    const auto changes = rp::domain::sceneryChanges(index, at(0), {0}, 2, 10);
    EXPECT_EQ(changes.hide, Ids{0});  // makes room for something closer
    EXPECT_EQ(changes.show, (Ids{1, 2}));
}

TEST(SceneryTest, AddsOnlyAFewPerPass) {
    const SceneryIndex index({anchor(1, 50), anchor(2, 50), anchor(3, 50)});
    EXPECT_EQ(rp::domain::sceneryChanges(index, at(0), {}, 10, 2).show, (Ids{0, 1}));
    EXPECT_EQ(rp::domain::sceneryChanges(index, at(0), {0, 1}, 10, 2).show, Ids{2});
}
