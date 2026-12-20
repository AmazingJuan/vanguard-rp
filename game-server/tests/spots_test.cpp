#include <gtest/gtest.h>

#include <chrono>
#include <string>
#include <vector>

#include "domain/chat_command.hpp"
#include "domain/key_hint.hpp"
#include "domain/layout.hpp"
#include "domain/work_text.hpp"
#include "domain/shop_counter.hpp"
#include "domain/spot.hpp"

using namespace rp::domain;

namespace {

Where at(float x, float y = 0, int interior = 0, int world = 0) { return {x, y, 0, interior, world}; }
}  // namespace

TEST(Spots, TheActionIsOfferedOnlyInsideItsRadius) {
    const SpotShape spot{0, 0, 0, 0, 0, 2.0f};
    EXPECT_TRUE(within(spot, at(1.9f)));
    EXPECT_FALSE(within(spot, at(2.1f)));
    EXPECT_FLOAT_EQ(distanceTo(spot, at(1.5f)), 1.5f);
}

TEST(Spots, OnlyTheMarkersThatChangedAreTouched) {
    using Kept = std::vector<int>;
    EXPECT_EQ(markersKept({"a", "b", "c"}, {"a", "c"}), (Kept{0, 2})) << "picking one up leaves the others";
    EXPECT_EQ(markersKept({"a"}, {"new", "a"}), (Kept{-1, 0}));
    EXPECT_EQ(markersKept({"a", "a"}, {"a", "a", "a"}), (Kept{0, 1, -1})) << "two equal things are two markers";
    EXPECT_EQ(markersKept({"a"}, {}), Kept{});
}

TEST(Spots, EachWorldHasItsOwnCounterAndAnyWorldMatchesAll) {
    const SpotShape mine{0, 0, 0, 17, 1001, 1.8f};
    EXPECT_TRUE(within(mine, at(1.0f, 0, 17, 1001)));
    EXPECT_FALSE(within(mine, at(1.0f, 0, 17, 1002)));
    EXPECT_FALSE(within(mine, at(1.0f)));  // same coordinates, another interior
    const SpotShape every{0, 0, 0, 17, kAnyWorld, 1.8f};
    EXPECT_TRUE(within(every, at(1.0f, 0, 17, 1234)));
    EXPECT_FALSE(within(every, at(1.0f, 0, 5, 1234)));
}

TEST(Spots, TheLabelNamesThePlaceAndWhatItDoes) {
    const std::string text = spotText("Central", "[F] Ver trabajos");
    EXPECT_NE(text.find("Central\n"), std::string::npos);
    EXPECT_NE(text.find("[F] Ver trabajos"), std::string::npos);
}

TEST(KeyHintLook, IsSkippedWhileNothingChanges) {
    const Look still{10, 20, 3, 0, 0, 1, false};
    EXPECT_TRUE(needsLook(std::nullopt, still, 0));
    EXPECT_FALSE(needsLook(still, still, 250));
    Look moved = still;
    moved.x += 0.05f;
    EXPECT_FALSE(needsLook(still, moved, 250));  // a nudge
    moved.x += 1.0f;
    EXPECT_TRUE(needsLook(still, moved, 250));
}

TEST(KeyHintLook, ChangesOfStateWindowOrPlaceForceALook) {
    const Look still{10, 20, 3, 0, 0, 1, false};
    Look other = still;
    other.state = 2;
    EXPECT_TRUE(needsLook(still, other, 250));
    other = still;
    other.dialog = true;
    EXPECT_TRUE(needsLook(still, other, 250));
    other = still;
    other.interior = 5;
    EXPECT_TRUE(needsLook(still, other, 250));
    other = still;
    other.world = 1001;
    EXPECT_TRUE(needsLook(still, other, 250));
}

TEST(KeyHintLook, AFullLookEverySecondEvenStandingStill) {
    const Look still{10, 20, 3, 0, 0, 1, false};
    EXPECT_FALSE(needsLook(still, still, kFullLookMs - 1));
    EXPECT_TRUE(needsLook(still, still, kFullLookMs));
}

TEST(ActionGate, OneEveryThreeSecondsAndNothingQueued) {
    using Clock = ActionGate::Clock;
    ActionGate gate;
    const auto start = Clock::now();
    EXPECT_TRUE(gate.allow(start));
    EXPECT_FALSE(gate.allow(start + std::chrono::milliseconds(500)));
    EXPECT_FALSE(gate.allow(start + std::chrono::milliseconds(2999)));
    EXPECT_TRUE(gate.allow(start + std::chrono::seconds(3)));
    EXPECT_FALSE(gate.allow(start + std::chrono::seconds(4)));  // the dropped ones are not paid back later
}

TEST(Work, DistancesReadEasily) {
    EXPECT_EQ(distanceText(850), "850 m");
    EXPECT_EQ(distanceText(1234), "1,2 km");
    EXPECT_EQ(distanceText(2960), "3,0 km");
}

TEST(Work, StopsAndOffersSayWhatMatters) {
    EXPECT_EQ(stopName(3, 11, "Hospital", false), "4/10 Hospital");
    EXPECT_EQ(offerRow("Basurero", "10 contenedores", 100), "Basurero: 10 contenedores - $100");
    for (const char* kind : {"garbage", "bus", "truck", "one added later"}) {
        for (const bool onFoot : {false, true}) {
            const auto words = workWords(kind, onFoot);
            EXPECT_FALSE(words.hint.empty() || words.doing.empty() || words.act.empty()) << kind;
            EXPECT_LE(words.hint.size(), 40u) << kind;
        }
    }
}

TEST(Work, AStopTakesStayingThereTheWholeTime) {
    Hold hold;
    using Step = Hold::Step;
    EXPECT_EQ(hold.look(false, 0, 3000), Step::Idle);
    EXPECT_EQ(hold.look(true, 1000, 3000), Step::Started);
    EXPECT_EQ(hold.look(true, 3900, 3000), Step::Going);
    EXPECT_EQ(hold.look(false, 3950, 3000), Step::Idle);  // moved away: from the start again
    EXPECT_EQ(hold.look(true, 4000, 3000), Step::Started);
    EXPECT_EQ(hold.look(true, 6999, 3000), Step::Going);
    EXPECT_EQ(hold.look(true, 7000, 3000), Step::Done);
}

TEST(ShopCounters, EveryShopInteriorHasOneAndOthersDoNot) {
    for (const int interior : {17, 11, 10, 5, 1, 15}) {
        const auto* counter = counterOf(interior);
        ASSERT_NE(counter, nullptr) << interior;
        EXPECT_GT(counter->z, 990.0f);  // inside the interiors' own height range
    }
    EXPECT_EQ(counterOf(0), nullptr);
    EXPECT_EQ(counterOf(3), nullptr);  // houses and offices have none
    EXPECT_GE(kShopTradeReach, kSpotRadius);  // buying is allowed from wherever F worked
}

TEST(ShopCounters, AreAWalkAwayFromWhereTheDoorBringsYouIn) {
    // The entrance of each interior (backend/src/world/interiors.ts) must not already be on the counter.
    struct Entry {
        int interior;
        float x, y;
    };
    for (const Entry e : {Entry{17, -25.88f, -185.87f}, Entry{11, 502.33f, -67.75f}, Entry{10, 362.84f, -75.08f},
                          Entry{5, 372.35f, -133.32f},
                          Entry{1, 286.15f, -40.64f}, Entry{15, 207.74f, -111.26f}}) {
        const auto* counter = counterOf(e.interior);
        ASSERT_NE(counter, nullptr);
        const float dx = counter->x - e.x, dy = counter->y - e.y;
        EXPECT_GT(dx * dx + dy * dy, 3.0f * 3.0f) << e.interior;
    }
}

TEST(Layout, TheJobCentreKeepsClearOfWhatIsOnScreenAndHoldsItsCards) {
    using namespace rp::domain::screen;
    for (const Rect other : {kChat, kNativeHud, kRadar, kMoneyDelta, kXpBar, kFeed, kHint, kNotice, kZone, kSkill}) {
        EXPECT_FALSE(intersect(kWork, other));
    }
    EXPECT_TRUE(inside(kWork, Rect{0, 0, 640, 448}));
    for (std::size_t i = 0; i < kWorkJobs; ++i) {
        EXPECT_TRUE(inside(workCard(i), kWork)) << i;
        EXPECT_LE(workCard(i).y + workCard(i).h, kWork.y + kWorkCrewTop) << i;
        if (i > 0) EXPECT_FALSE(intersect(workCard(i), workCard(i - 1))) << i;
    }
    for (std::size_t i = 0; i < kWorkGuests; ++i) {
        EXPECT_TRUE(inside(workGuest(i), kWork)) << i;
        if (i > 0) EXPECT_FALSE(intersect(workGuest(i), workGuest(i - 1))) << i;
    }
    EXPECT_LE(DrawBudget::kWork, DrawBudget::kBoardWindow + DrawBudget::kBoardHeader + DrawBudget::kBoardCards);
}
