#include <gtest/gtest.h>

#include "domain/lying.hpp"

using namespace rp::domain;

namespace {

GroundItem crate(int id, float x, int interior = 0, int world = 0) {
    return {id, "crate:gun:m4:CJ-000001", "Caja de M4", kWeaponCrateModel, {x, 0, 10, 30, interior, world}, 0, 10};
}
using Ids = std::vector<int>;

}  // namespace

TEST(Lying, CratesAndWeaponsStayStillAndTheRestTurns) {
    GroundItem item = crate(1, 0);
    EXPECT_TRUE(liesStill(item));
    item = {2, "weapon:m4:VG-000001", "M4", 356, {}};
    EXPECT_TRUE(liesStill(item));
    item = {3, "soda", "Refresco", 1546, {}};
    EXPECT_FALSE(liesStill(item));
}

TEST(Lying, TheyRestOnTheFloorTurnedAsTheyWereLeft) {
    const auto box = restingOf(crate(1, 0));
    EXPECT_FLOAT_EQ(box.at.z, 10 - kFloorBelowDrop + kWeaponCrateHalf);
    EXPECT_FLOAT_EQ(box.rotation.x, 0);
    EXPECT_FLOAT_EQ(box.rotation.z, 30);
    EXPECT_FLOAT_EQ(restingOf({2, "weapon:m4:VG-000001", "M4", 356, {}}).rotation.x, 90) << "on its side";
}

TEST(Lying, ACrateGoesAStepAheadAndStillWithinReach) {
    const Spot me{0, 0, 10, 90, 0, 0};  // facing west
    const Spot left = inFront(me);
    EXPECT_NEAR(left.x, -kStep, 0.001f);
    EXPECT_NEAR(left.y, 0, 0.001f);
    GroundItem item = crate(1, 0);
    item.at = left;
    EXPECT_NE(itemAt({item}, me), nullptr);
    const Spot away = awayFrom(me, 5, 0);
    EXPECT_NEAR(away.x, -kStep, 0.001f) << "not between them and the car";
    EXPECT_NEAR(awayFrom(me, 0, 0).x, 0, 0.001f);
}

TEST(Lying, OnlyWhoIsNearInTheSamePlaceSeesThemAndTheClosestFirst) {
    const std::vector<GroundItem> items{crate(7, 30), crate(8, 10), crate(9, 10, 3), crate(10, 10, 0, 5), crate(11, 63)};
    const Viewer me{{0, 0, 10}, 0, 0};
    EXPECT_EQ(lyingAround(items, me, {}, 60, 10), (Ids{8, 7}));
    EXPECT_EQ(lyingAround(items, me, {11}, 60, 10), (Ids{8, 7, 11})) << "already shown: it stays a bit longer";
    EXPECT_EQ(lyingAround(items, me, {}, 60, 1), Ids{8});
}
