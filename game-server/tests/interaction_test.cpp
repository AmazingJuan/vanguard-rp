#include <gtest/gtest.h>

#include "domain/interaction_rank.hpp"

using namespace rp::domain;

namespace {
Candidate primary(int priority, float distance = -1.0f) { return {Role::Primary, priority, distance}; }
Candidate secondary() { return {Role::Secondary, 0, -1.0f}; }
Candidate general() { return {Role::General, 0, -1.0f}; }
}  // namespace

TEST(InteractionRank, OnlyPrimaryOptionsRunOnATap) {
    EXPECT_FALSE(primaryOf({}));
    EXPECT_FALSE(primaryOf({secondary(), general(), secondary()}));
    EXPECT_EQ(primaryOf({general(), secondary(), primary(priority::kJob)}), 2u);
}

TEST(InteractionRank, PriorityDecidesThenDistanceThenOrder) {
    EXPECT_EQ(primaryOf({primary(priority::kDoor), primary(priority::kShop), primary(priority::kVehicle)}), 1u);
    EXPECT_EQ(primaryOf({primary(priority::kJob), primary(priority::kOngoing)}), 1u);
    EXPECT_EQ(primaryOf({primary(priority::kGround), primary(priority::kTalk), primary(priority::kJob)}), 0u);
    EXPECT_EQ(primaryOf({primary(priority::kTalk, 3.0f), primary(priority::kTalk, 1.5f)}), 1u);
    EXPECT_EQ(primaryOf({primary(priority::kTalk, 1.5f), primary(priority::kTalk, 3.0f)}), 0u);
    EXPECT_EQ(primaryOf({primary(priority::kTalk), primary(priority::kTalk, 1.0f)}), 0u);  // unknown: provider order
    EXPECT_EQ(primaryOf({primary(priority::kJob), primary(priority::kJob)}), 0u);
    EXPECT_EQ(primaryOf({primary(priority::kDoor), primary(priority::kDoor, 2.0f)}), 0u);
}

TEST(InteractionRank, TheListShowsTheTapFirstThenThePlaceThenGeneral) {
    const std::vector<Candidate> options = {general(), secondary(), primary(priority::kDoor), general(),
                                            primary(priority::kJob)};
    const std::vector<std::size_t> expected = {4, 1, 2, 0, 3};
    EXPECT_EQ(listOrder(options), expected);
    EXPECT_EQ(listOrder({general()}), std::vector<std::size_t>{0});
    EXPECT_TRUE(listOrder({}).empty());
}

TEST(InteractionRank, KnowsWhenThereIsMoreOfThePlace) {
    EXPECT_FALSE(hasMoreHere({primary(priority::kJob), general()}));
    EXPECT_TRUE(hasMoreHere({primary(priority::kJob), secondary()}));
    EXPECT_TRUE(hasMoreHere({primary(priority::kJob), primary(priority::kDoor)}));
    EXPECT_TRUE(hasMoreHere({secondary()}));
    EXPECT_FALSE(hasMoreHere({}));
}

TEST(InteractionRank, TapOrHoldFromTheTimes) {
    EXPECT_EQ(pressStep(0, false, false), PressStep::Wait);
    EXPECT_EQ(pressStep(kHoldMs - 1, false, false), PressStep::Wait);
    EXPECT_EQ(pressStep(kHoldMs, false, false), PressStep::OpenList);
    EXPECT_EQ(pressStep(kHoldMs + 500, false, true), PressStep::Wait);  // already open: nothing more while held
    EXPECT_EQ(pressStep(120, true, false), PressStep::RunPrimary);
    EXPECT_EQ(pressStep(kHoldMs - 1, true, false), PressStep::RunPrimary);
    EXPECT_EQ(pressStep(kHoldMs, true, false), PressStep::OpenList);  // the tick missed it: still a hold
    EXPECT_EQ(pressStep(900, true, true), PressStep::Ignore);         // the release after the list opened
}

TEST(InteractionRank, ADoubleTapRunsOnce) {
    EXPECT_TRUE(tapIsRepeat(0));
    EXPECT_TRUE(tapIsRepeat(kTapGuardMs - 1));
    EXPECT_FALSE(tapIsRepeat(kTapGuardMs));
    EXPECT_FALSE(tapIsRepeat(5000));
}
