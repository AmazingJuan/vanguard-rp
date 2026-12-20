#include <gtest/gtest.h>

#include "domain/weapon.hpp"

using rp::domain::Arsenal;
using rp::domain::Weapon;
using Seen = rp::domain::Arsenal::Seen;
using Change = rp::domain::Arsenal::Change;
using namespace std::chrono_literals;

namespace {

const Arsenal::Time kStart = Arsenal::Time{} + 1000s;
const auto kLater = kStart + Arsenal::kGrace;

Weapon pistol(int rounds, int loads = 1, int spare = 0) {
    return {"weapon:pistol:VG-000001", "Pistola 9 mm", 22, 346, false, rounds, loads, 17, spare};
}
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
    EXPECT_NE(a.sync({}, kLater), Change::None);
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

TEST(Arsenal, TheMagazinesOfTheBagAreThereFromTheStartAndLeaveOneByOne) {
    Arsenal a = with({pistol(17, 1, 2)});
    const Weapon& gun = *a.byGameId(22);
    EXPECT_EQ(gun.bullets(), 51);
    EXPECT_EQ(a.report(22, 35, kLater), Seen::Spent);
    EXPECT_EQ(gun.rounds, 1);
    EXPECT_EQ(a.report(22, 34, kLater), Seen::Loaded) << "when the game reloads";
    EXPECT_EQ(gun.rounds, 17);
    EXPECT_EQ(gun.spare, 1);
    EXPECT_EQ(gun.loads, 2);
    EXPECT_EQ(a.report(22, 10, kLater), Seen::Loaded) << "several shots at once";
    EXPECT_EQ(gun.rounds, 10);
    EXPECT_EQ(gun.spare, 0);
    EXPECT_EQ(a.report(22, 11, kLater), Seen::TooMany);
    EXPECT_EQ(a.report(22, 0, kLater), Seen::Same);
    EXPECT_EQ(a.report(22, 0, kLater + 2s), Seen::Empty);
    EXPECT_EQ(gun.bullets(), 0);
}

TEST(Arsenal, AWeaponThatVanishesWithBulletsToSpareIsNotEmpty) {
    Arsenal a = with({pistol(17, 1, 2)});
    a.report(22, std::nullopt, kLater);
    EXPECT_EQ(a.report(22, std::nullopt, kLater + 2s), Seen::Lost);
    EXPECT_EQ(a.byGameId(22)->bullets(), 51);
}

TEST(Arsenal, AnswersFromBeforeTheLastShotsGiveNothingBack) {
    Arsenal a = with({pistol(17, 1, 2)});
    a.report(22, 30, kLater);
    EXPECT_EQ(a.sync({pistol(17, 1, 2)}, kLater), Change::None) << "it does not know of the shots nor the magazine";
    EXPECT_EQ(a.byGameId(22)->bullets(), 30);
    EXPECT_EQ(a.sync({pistol(13, 2, 1)}, kLater), Change::None);
    EXPECT_EQ(a.byGameId(22)->loads, 2);
}

TEST(Arsenal, GettingOrLeavingMagazinesOnlyChangesTheBullets) {
    Arsenal a = with({pistol(17), rifle(40)});
    EXPECT_EQ(a.sync({pistol(17, 1, 1), rifle(40)}, kLater), Change::Bullets);
    EXPECT_EQ(a.changed(), std::vector<int>{22});
    EXPECT_EQ(a.byGameId(22)->bullets(), 34);
    a.given(kLater, Arsenal::kShortGrace);
    EXPECT_EQ(a.report(22, 16, kLater + 500ms), Seen::Same) << "from before they arrived";
    EXPECT_EQ(a.report(22, 33, kLater + 1s), Seen::Spent);
    EXPECT_EQ(a.sync({pistol(16), rifle(40)}, kLater), Change::Bullets) << "dropped";
    EXPECT_EQ(a.byGameId(22)->bullets(), 16);
}

TEST(Arsenal, AMagazineBringsAnEmptyWeaponBack) {
    Arsenal a = with({pistol(0)});
    EXPECT_EQ(a.sync({pistol(17, 2)}, kLater), Change::Weapons) << "the client has lost it";
    EXPECT_EQ(a.byGameId(22)->rounds, 17);
}

TEST(Arsenal, ANewWeaponComesAsTheBackendSays) {
    Arsenal a = with({pistol(17)});
    EXPECT_NE(a.sync({pistol(17), rifle(33)}, kLater), Change::None);
    EXPECT_EQ(a.byKey("weapon:m4:VG-000002")->rounds, 33);
    EXPECT_EQ(a.sync({pistol(17), rifle(33)}, kLater), Change::None);
}
