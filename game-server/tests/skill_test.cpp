#include <gtest/gtest.h>

#include "domain/skill.hpp"

using rp::domain::Skill;
using rp::domain::SkillParams;

namespace {

/// Holds the key whenever the marker is below the zone's middle: a competent player.
Skill::State play(Skill& skill, int totalMs, int frameMs = 30) {
    for (int t = 0; t < totalMs && !skill.over(); t += frameMs) {
        const bool held = skill.marker() < (skill.zoneLow() + skill.zoneHigh()) / 2.0f;
        skill.advance(frameMs, held);
    }
    return skill.state();
}

}  // namespace

TEST(Skill, TheMarkerRisesWhenHeldAndFallsWhenReleased) {
    Skill skill({3000, 1, 20, 12000}, 7);
    skill.advance(500, true);
    const float high = skill.marker();
    EXPECT_GT(high, 0.0f);
    skill.advance(3000, false);  // it has weight: it goes on a little, then falls all the way
    EXPECT_FLOAT_EQ(skill.marker(), 0.0f);
}

TEST(Skill, TheMarkerNeverLeavesTheBar) {
    Skill skill({3000, 5, 20, 12000}, 3);
    skill.advance(5000, true);
    EXPECT_LE(skill.marker(), 1.0f);
    EXPECT_FLOAT_EQ(skill.marker(), 1.0f);
}

TEST(Skill, TheSameSeedPlaysTheSame) {
    Skill a({3000, 6, 20, 12000}, 42), b({3000, 6, 20, 12000}, 42), c({3000, 6, 20, 12000}, 43);
    play(a, 2000);
    play(b, 2000);
    play(c, 2000);
    EXPECT_EQ(a.elapsedMs(), b.elapsedMs());
    EXPECT_FLOAT_EQ(a.marker(), b.marker());
    EXPECT_FLOAT_EQ(a.zoneLow(), b.zoneLow());
    EXPECT_NE(a.zoneLow(), c.zoneLow());
}

TEST(Skill, TheFrameLengthDoesNotChangeTheOutcome) {
    Skill a({3000, 4, 25, 12000}, 9), b({3000, 4, 25, 12000}, 9);
    for (int i = 0; i < 100; ++i) a.advance(10, i % 20 < 10);
    for (int i = 0; i < 20; ++i) b.advance(50, (i * 50) % 200 < 100);
    EXPECT_EQ(a.elapsedMs(), b.elapsedMs());
}

TEST(Skill, TheZoneStaysOnTheBarAndMovesFasterWithSpeed) {
    Skill slow({3000, 1, 30, 60000}, 5), fast({3000, 10, 30, 60000}, 5);
    float slowTravel = 0, fastTravel = 0, lastSlow = slow.zoneLow(), lastFast = fast.zoneLow();
    for (int i = 0; i < 300; ++i) {
        slow.advance(10, false);
        fast.advance(10, false);
        slowTravel += std::abs(slow.zoneLow() - lastSlow);
        fastTravel += std::abs(fast.zoneLow() - lastFast);
        lastSlow = slow.zoneLow();
        lastFast = fast.zoneLow();
        ASSERT_GE(fast.zoneLow(), -0.0001f);
        ASSERT_LE(fast.zoneHigh(), 1.0001f);
    }
    EXPECT_GT(fastTravel, slowTravel * 3.0f);
}

TEST(Skill, TimeInsideTheZoneWins) {
    Skill skill({2000, 2, 40, 20000}, 11);
    EXPECT_EQ(play(skill, 20000), Skill::State::Won);
    EXPECT_GE(skill.insideMs(), 2000);
    EXPECT_GE(skill.elapsedMs(), skill.insideMs());  // never reports less than it took
}

TEST(Skill, NotHoldingRunsOutTheTimeAndLoses) {
    Skill skill({3000, 3, 10, 4000}, 2);  // the marker rests at the bottom, the zone avoids it
    skill.advance(10000, false);
    EXPECT_EQ(skill.state(), Skill::State::Lost);
    EXPECT_EQ(skill.elapsedMs(), 4000);
}

TEST(Skill, OnceOverItDoesNotMove) {
    Skill skill({1000, 3, 90, 5000}, 1);
    skill.advance(5000, true);
    ASSERT_TRUE(skill.over());
    const int elapsed = skill.elapsedMs();
    skill.advance(1000, true);
    EXPECT_EQ(skill.elapsedMs(), elapsed);
}

TEST(Skill, NonsenseParametersAreBroughtInRange) {
    Skill skill({0, 99, 500, 0}, 0);
    EXPECT_EQ(skill.params().speed, 10);
    EXPECT_EQ(skill.params().zone, 90);
    EXPECT_GT(skill.params().limitMs, skill.params().fatigueMs);
}
