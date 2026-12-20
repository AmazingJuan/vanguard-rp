#include <gtest/gtest.h>

#include "domain/weapon.hpp"

using rp::domain::Arsenal;
using rp::domain::Weapon;
using Seen = rp::domain::Arsenal::Seen;
using namespace std::chrono_literals;

namespace {

const Arsenal::Time kStart = Arsenal::Time{} + 1000s;
const auto kLater = kStart + Arsenal::kGrace;

Weapon pistol(int rounds, int loads = 1) { return {"weapon:pistol:VG-000001", "Pistola 9 mm", 22, 346, false, rounds, loads, 17}; }
Weapon rifle(int rounds) { return {"weapon:m4:VG-000002", "M4", 31, 356, true, rounds, 1, 50}; }

Arsenal with(std::vector<Weapon> weapons) {
    Arsenal a;
    a.sync(std::move(weapons), kStart);
    a.given(kStart);
    return a;
}

}  // namespace

TEST(Weapon, KeysSayWhatTheyAre) {
    EXPECT_TRUE(rp::domain::isWeapon("weapon:m4:VG-000002"));
    EXPECT_TRUE(rp::domain::touchesWeapons("mag_m4"));
    EXPECT_FALSE(rp::domain::touchesWeapons("soda"));
    EXPECT_EQ(rp::domain::serialOf("weapon:m4:VG-000002"), "VG-000002");
    EXPECT_EQ(rp::domain::roundsText(0), "Sin balas");
    EXPECT_EQ(rp::domain::roundsText(1), "1 bala");
}

TEST(Arsenal, OnlyWhatWasGivenIsAllowedAndWhatWasJustTakenIsForgiven) {
    Arsenal a = with({pistol(17)});
    EXPECT_TRUE(a.allows(0, kStart));
    EXPECT_TRUE(a.allows(22, kStart));
    EXPECT_FALSE(a.allows(31, kStart));
    EXPECT_TRUE(a.sync({}, kLater));
    EXPECT_TRUE(a.allows(22, kLater + 1s));
    EXPECT_FALSE(a.allows(31, kLater + 1s)) << "the grace is only for the one taken away";
    EXPECT_FALSE(a.allows(22, kLater + Arsenal::kGrace));
}

TEST(Arsenal, BulletsOnlyGoDown) {
    Arsenal a = with({pistol(17)});
    EXPECT_EQ(a.report(22, 5, kStart + 1s), Seen::Same) << "still catching up";
    EXPECT_EQ(a.report(22, 12, kLater), Seen::Spent);
    EXPECT_EQ(a.report(22, 12, kLater), Seen::Same);
    EXPECT_EQ(a.report(22, 500, kLater), Seen::TooMany);
    EXPECT_EQ(a.byGameId(22)->rounds, 12);
    EXPECT_TRUE(a.takeUnsaved());
    EXPECT_FALSE(a.takeUnsaved());
}

TEST(Arsenal, AWeaponIsEmptyOnlyIfItStaysThatWay) {
    Arsenal a = with({pistol(17)});
    EXPECT_EQ(a.report(22, std::nullopt, kLater), Seen::Same);
    EXPECT_EQ(a.report(22, 17, kLater + 1s), Seen::Same) << "only a hiccup";
    EXPECT_EQ(a.report(22, 0, kLater + 2s), Seen::Same);
    EXPECT_EQ(a.report(22, 0, kLater + 3s), Seen::Same);
    EXPECT_EQ(a.report(22, 0, kLater + 4s), Seen::Empty);
    EXPECT_EQ(a.byGameId(22)->rounds, 0);
    EXPECT_EQ(a.report(22, 0, kLater + 9s), Seen::Same) << "said once";
}

TEST(Arsenal, AMagazineAddsToWhatIsLeftAndShotsMeanwhileAreNotGivenBack) {
    Arsenal a = with({pistol(17)});
    a.report(22, 10, kLater);
    EXPECT_FALSE(a.sync({pistol(17)}, kLater)) << "an answer from before the shots";
    EXPECT_EQ(a.byGameId(22)->rounds, 10);
    EXPECT_TRUE(a.sync({pistol(29, 2)}, kLater)) << "the backend thought there were 12 left";
    EXPECT_EQ(a.byGameId(22)->rounds, 27);
    EXPECT_FALSE(a.sync({pistol(12, 1)}, kLater)) << "late, from before the magazine";
    EXPECT_EQ(a.byGameId(22)->rounds, 27);
    EXPECT_EQ(a.byGameId(22)->loads, 2);
}

TEST(Arsenal, ANewWeaponComesAsTheBackendSays) {
    Arsenal a = with({pistol(17)});
    EXPECT_TRUE(a.sync({pistol(17), rifle(33)}, kLater));
    EXPECT_EQ(a.byKey("weapon:m4:VG-000002")->rounds, 33);
    EXPECT_FALSE(a.sync({pistol(17), rifle(33)}, kLater));
}
