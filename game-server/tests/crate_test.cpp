#include <gtest/gtest.h>

#include "domain/crate.hpp"

using namespace rp::domain;

TEST(Crate, KeysAndModelsSayWhatIsACrate) {
    EXPECT_TRUE(isCrate("crate:gun:m4:CJ-000001"));
    EXPECT_FALSE(isCrate("weapon:m4:VG-000001"));
    EXPECT_FALSE(isCrate(""));
    EXPECT_TRUE(isCrateModel(kWeaponCrateModel));
    EXPECT_TRUE(isCrateModel(kAmmoCrateModel));
    EXPECT_FALSE(isCrateModel(0));
    EXPECT_FALSE(isCrateModel(18632));  // the fishing rod
}

TEST(Crate, TheWorkshopTellsFullFromEmpty) {
    EXPECT_EQ(madeOf("pistol"), Made::Loose);
    EXPECT_EQ(madeOf("mag_m4"), Made::Loose);
    EXPECT_EQ(madeOf("crate:gun:m4:full"), Made::FullCrate);
    EXPECT_EQ(madeOf("crate:ammo:m4:empty"), Made::EmptyCrate);
}
