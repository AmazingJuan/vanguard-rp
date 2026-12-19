#include <gtest/gtest.h>

#include "domain/anticheat.hpp"

using rp::domain::Vitals;
using rp::domain::Watch;
using rp::domain::Window;
using namespace std::chrono_literals;

namespace {
const Watch::Time kStart = Watch::Time{} + 1000s;
}

TEST(Anticheat, RunningIsFineJumpingAcrossTheCityIsNot) {
    Watch watch;
    EXPECT_FALSE(watch.moved({0, 0, 0}, false, kStart));
    EXPECT_FALSE(watch.moved({8, 0, 0}, false, kStart + 1s));
    const auto back = watch.moved({500, 0, 0}, false, kStart + 2s);
    ASSERT_TRUE(back);
    EXPECT_FLOAT_EQ(back->x, 8);
}

TEST(Anticheat, CarsFallsAndLagAreNotTeleports) {
    Watch watch;
    watch.moved({0, 0, 500}, true, kStart);
    EXPECT_FALSE(watch.moved({80, 0, 500}, true, kStart + 1s));
    EXPECT_FALSE(watch.moved({80, 0, 5}, false, kStart + 2s));
    EXPECT_FALSE(watch.moved({200, 0, 5}, false, kStart + 8s)) << "distance counts per second of silence";
}

TEST(Anticheat, TheServerMayMoveAnyone) {
    Watch watch;
    watch.moved({0, 0, 0}, false, kStart);
    watch.expectMove(kStart + 1s);
    EXPECT_FALSE(watch.moved({2000, 0, 0}, false, kStart + 2s));
    EXPECT_FALSE(watch.moved({2005, 0, 0}, false, kStart + 10s));
}

TEST(Anticheat, HealthOnlyGoesUpWhenTheServerSaysSo) {
    Watch watch;
    watch.grant({60, 0}, kStart);
    EXPECT_FALSE(watch.claims({100, 0}, kStart + 1s)) << "the client has not applied it yet";
    EXPECT_FALSE(watch.claims({40, 0}, kStart + 5s));
    const auto real = watch.claims({100, 100}, kStart + 6s);
    ASSERT_TRUE(real);
    EXPECT_FLOAT_EQ(real->health, 40);
    EXPECT_FLOAT_EQ(real->armour, 0);
    watch.grant({100, 0}, kStart + 20s);
    EXPECT_FALSE(watch.claims({100, 0}, kStart + 30s));
}

TEST(Anticheat, StrikesExpire) {
    Window strikes(60s);
    EXPECT_EQ(strikes.add(kStart), 1);
    EXPECT_EQ(strikes.add(kStart + 30s), 2);
    EXPECT_EQ(strikes.add(kStart + 120s), 1);
}
