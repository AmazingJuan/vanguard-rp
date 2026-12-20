#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "domain/interaction_rank.hpp"

using namespace rp::domain;

namespace {
Candidate primary(int priority, float distance = -1.0f) { return {Role::Primary, priority, distance}; }
Candidate secondary() { return {Role::Secondary, 0, -1.0f}; }
Candidate general() { return {Role::General, 0, -1.0f}; }
constexpr float kNone = -1.0f;  // no vehicle at hand
}  // namespace

TEST(InteractionRank, OnlyPrimaryOptionsRunOnF) {
    EXPECT_FALSE(primaryOf({}));
    EXPECT_FALSE(primaryOf({secondary(), general(), secondary()}));
    EXPECT_EQ(primaryOf({general(), secondary(), primary(priority::kPier)}), 2u);
    EXPECT_FALSE(actionFor({secondary(), general()}, kNone));
}

TEST(InteractionRank, TheOrderOfThePriorities) {
    EXPECT_LT(priority::kOngoing, priority::kGround);
    EXPECT_LT(priority::kGround, priority::kSpot);
    EXPECT_LT(priority::kSpot, priority::kTalk);
    EXPECT_LT(priority::kTalk, priority::kDoor);
    EXPECT_LT(priority::kDoor, priority::kLoad);
    EXPECT_LT(priority::kLoad, priority::kPier);
    EXPECT_LT(priority::kPier, priority::kPerson);
}

TEST(InteractionRank, PriorityDecidesThenDistanceThenOrder) {
    EXPECT_EQ(primaryOf({primary(priority::kDoor), primary(priority::kPier), primary(priority::kPerson)}), 0u);
    EXPECT_EQ(primaryOf({primary(priority::kPier), primary(priority::kOngoing)}), 1u);
    EXPECT_EQ(primaryOf({primary(priority::kGround), primary(priority::kTalk), primary(priority::kPier)}), 0u);
    EXPECT_EQ(primaryOf({primary(priority::kTalk, 3.0f), primary(priority::kTalk, 1.5f)}), 1u);
    EXPECT_EQ(primaryOf({primary(priority::kTalk, 1.5f), primary(priority::kTalk, 3.0f)}), 0u);
    EXPECT_EQ(primaryOf({primary(priority::kTalk), primary(priority::kTalk, 1.0f)}), 0u);  // unknown: provider order
    EXPECT_EQ(primaryOf({primary(priority::kDoor), primary(priority::kDoor, 2.0f)}), 0u);
}

TEST(InteractionRank, TheOngoingActivityBeatsEverything) {
    EXPECT_EQ(primaryOf({primary(priority::kSpot, 0.5f), primary(priority::kOngoing, 0.0f), primary(priority::kGround)}),
              1u);
}

TEST(InteractionRank, TheSpotYouStandInBeatsTheDoor) {
    // A shop counter, and the way out of it a few steps away: the counter.
    EXPECT_EQ(primaryOf({primary(priority::kDoor, 1.0f), primary(priority::kSpot, 1.5f)}), 1u);
    // At the exit door itself (no spot within reach) the door is what is left.
    EXPECT_EQ(primaryOf({primary(priority::kDoor, 1.0f)}), 0u);
}

TEST(InteractionRank, ADoorBeatsThePierAndThePersonBesideYouComesLast) {
    EXPECT_EQ(primaryOf({primary(priority::kPier), primary(priority::kDoor, 1.0f)}), 1u);
    EXPECT_EQ(primaryOf({primary(priority::kPerson, 0.5f), primary(priority::kSpot, 1.5f)}), 1u);
    EXPECT_EQ(primaryOf({primary(priority::kPerson, 0.5f), primary(priority::kPier)}), 1u);
    EXPECT_EQ(primaryOf({primary(priority::kPerson, 0.5f), primary(priority::kDoor, 1.7f)}), 1u);
    EXPECT_EQ(primaryOf({primary(priority::kPerson, 2.0f), primary(priority::kPerson, 1.0f)}), 1u);  // the nearest
    EXPECT_EQ(primaryOf({primary(priority::kPerson, 0.5f)}), 0u);  // alone, it is what F does
}

TEST(InteractionRank, AVehicleCloserThanTheTargetLeavesFToTheGame) {
    const std::vector<Candidate> door{primary(priority::kDoor, 1.5f)};
    EXPECT_EQ(actionFor(door, kNone), 0u);
    EXPECT_FALSE(actionFor(door, 1.0f));         // the car is closer than the door
    EXPECT_EQ(actionFor(door, 2.0f), 0u);        // the door is closer than the car
    EXPECT_EQ(actionFor(door, 1.5f), 0u);        // a tie goes to the action
    EXPECT_EQ(actionFor(door, kVehicleReach + 0.1f), 0u);  // out of the game's reach
    EXPECT_FALSE(actionFor({primary(priority::kSpot, 3.0f)}, 2.5f));
    EXPECT_FALSE(actionFor({primary(priority::kPerson, 2.5f)}, 2.0f));
}

TEST(InteractionRank, WithoutADistanceAVehicleAtHandWins) {
    EXPECT_FALSE(actionFor({primary(priority::kPier)}, 3.0f));  // an area: no target to compare
    EXPECT_FALSE(actionFor({primary(priority::kPier)}, 0.5f));
    EXPECT_EQ(actionFor({primary(priority::kPier)}, kVehicleReach + 1.0f), 0u);
}

TEST(InteractionRank, WhatIsUnderWayIsNeverGivenUp) {
    EXPECT_EQ(actionFor({primary(priority::kOngoing, 0.0f)}, 1.0f), 0u);
    EXPECT_EQ(actionFor({primary(priority::kOngoing, 0.0f)}, 0.0f), 0u);
}

TEST(InteractionRank, TheVehicleRuleIsAppliedToTheBestOptionOnly) {
    // The best one (the spot) is nearer than the car: it runs even though the door is farther.
    EXPECT_EQ(actionFor({primary(priority::kDoor, 3.5f), primary(priority::kSpot, 1.0f)}, 2.0f), 1u);
    // The best one is farther than the car: nothing, whatever the rest says.
    EXPECT_FALSE(actionFor({primary(priority::kDoor, 0.5f), primary(priority::kSpot, 3.0f)}, 2.0f));
}

TEST(InteractionRank, TheLineAndTheKeyShareTheChoice) {
    struct Entry {
        std::string label;
        Candidate c;
    };
    const std::vector<Entry> entries{{"Interactuar con Ana", primary(priority::kPerson, 1.0f)},
                                     {"Esta puerta: Casa", secondary()},
                                     {"Comprar o vender", primary(priority::kSpot, 1.2f)}};
    std::vector<Candidate> candidates;
    for (const auto& e : entries) candidates.push_back(e.c);
    const auto chosen = actionFor(candidates, kNone);
    ASSERT_TRUE(chosen);
    EXPECT_EQ(entries[*chosen].label, "Comprar o vender");  // what the line shows is what the key runs
}

TEST(InteractionRank, ADoublePressRunsOnce) {
    EXPECT_TRUE(tapIsRepeat(0));
    EXPECT_TRUE(tapIsRepeat(kTapGuardMs - 1));
    EXPECT_FALSE(tapIsRepeat(kTapGuardMs));
    EXPECT_FALSE(tapIsRepeat(5000));
}
