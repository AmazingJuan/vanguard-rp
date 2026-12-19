#include <gtest/gtest.h>

#include <chrono>
#include <string>
#include <vector>

#include "domain/chat_command.hpp"
#include "domain/key_hint.hpp"
#include "domain/layout.hpp"
#include "domain/offers.hpp"
#include "domain/shop_counter.hpp"
#include "domain/spot.hpp"

using namespace rp::domain;

namespace {

Where at(float x, float y = 0, int interior = 0, int world = 0) { return {x, y, 0, interior, world}; }

// One spot at the origin: fires within 2 m, re-arms past 3 m.
const std::vector<SpotShape> kOne{{1, 0, 0, 0, 0, 0, 2.0f, 3.0f}};

}  // namespace

TEST(Spots, FiresOnceWhenSteppingIn) {
    SpotWatch watch;
    EXPECT_EQ(watch.step(kOne, at(8), true), -1);
    EXPECT_EQ(watch.step(kOne, at(5), true), -1);
    EXPECT_EQ(watch.step(kOne, at(1.5f), true), 1);
    EXPECT_EQ(watch.step(kOne, at(1.0f), true), -1);  // standing in it: not again
    EXPECT_EQ(watch.step(kOne, at(0.5f), true), -1);
}

TEST(Spots, ItIsArmedAgainOnlyPastTheExitRadius) {
    SpotWatch watch;
    watch.step(kOne, at(8), true);
    EXPECT_EQ(watch.step(kOne, at(1.5f), true), 1);
    EXPECT_EQ(watch.step(kOne, at(2.5f), true), -1);  // out of the radius, not yet out of the spot
    EXPECT_EQ(watch.step(kOne, at(1.9f), true), -1);  // and back in: still the same stay
    EXPECT_EQ(watch.step(kOne, at(3.5f), true), -1);  // really out
    EXPECT_EQ(watch.step(kOne, at(2.5f), true), -1);  // between the radii does not arm it
    EXPECT_EQ(watch.step(kOne, at(1.9f), true), 1);   // a new visit
}

TEST(Spots, AppearingInsideDoesNotFire) {
    SpotWatch watch;
    EXPECT_EQ(watch.step(kOne, at(1.0f), true), -1);  // logged in, spawned or teleported on it
    EXPECT_EQ(watch.step(kOne, at(0.5f), true), -1);
    EXPECT_EQ(watch.step(kOne, at(5), true), -1);
    EXPECT_EQ(watch.step(kOne, at(1.0f), true), 1);  // after leaving, it works
}

TEST(Spots, ATeleportOrADoorIsNotWalkingIn) {
    SpotWatch far;
    far.step(kOne, at(60), true);
    EXPECT_EQ(far.step(kOne, at(1.0f), true), -1);  // 59 m at once
    SpotWatch door;
    door.step(kOne, at(1.0f, 0, 5, 1000), true);
    EXPECT_EQ(door.step(kOne, at(1.0f, 0, 0, 0), true), -1);  // through a door onto it
}

TEST(Spots, ABlockedStepInDoesNotFireWhenTheWindowCloses) {
    SpotWatch watch;
    watch.step(kOne, at(8), true);
    EXPECT_EQ(watch.step(kOne, at(1.5f), false), -1);  // a window was open when they arrived
    EXPECT_EQ(watch.step(kOne, at(1.5f), true), -1);   // and now it is closed, still inside
    EXPECT_EQ(watch.step(kOne, at(1.2f), true), -1);
    watch.step(kOne, at(8), true);
    EXPECT_EQ(watch.step(kOne, at(1.5f), true), 1);  // only coming back counts
}

TEST(Spots, CancellingTheWindowItOpenedDoesNotOpenItAgain) {
    SpotWatch watch;
    watch.step(kOne, at(8), true);
    EXPECT_EQ(watch.step(kOne, at(1.5f), true), 1);  // opens the window
    EXPECT_EQ(watch.step(kOne, at(1.5f), false), -1);
    EXPECT_EQ(watch.step(kOne, at(1.5f), true), -1);  // closed with Escape, still there
    EXPECT_TRUE(watch.unchanged(at(1.5f)));
}

TEST(Spots, DrivingThroughOrGettingOutInsideDoesNotFire) {
    SpotWatch watch;
    watch.step(kOne, at(8), false);
    EXPECT_EQ(watch.step(kOne, at(4), false), -1);
    EXPECT_EQ(watch.step(kOne, at(1.5f), false), -1);  // in a vehicle
    EXPECT_EQ(watch.step(kOne, at(1.5f), true), -1);   // got out inside
}

TEST(Spots, EachWorldHasItsOwnCounterAndAnyWorldMatchesAll) {
    const std::vector<SpotShape> counters{{1, 0, 0, 0, 17, 1001, 1.8f, 2.6f}, {2, 0, 0, 0, 17, 1002, 1.8f, 2.6f}};
    SpotWatch a, b;
    a.step(counters, at(6, 0, 17, 1002), true);
    EXPECT_EQ(a.step(counters, at(1.0f, 0, 17, 1002), true), 2);
    b.step(counters, at(6, 0, 17, 1001), true);
    EXPECT_EQ(b.step(counters, at(1.0f, 0, 17, 1001), true), 1);
    SpotWatch outdoors;
    outdoors.step(counters, at(6), true);
    EXPECT_EQ(outdoors.step(counters, at(1.0f), true), -1);  // same coordinates, another interior
    const std::vector<SpotShape> every{{3, 0, 0, 0, 17, kAnyWorld, 1.8f, 2.6f}};
    SpotWatch any;
    any.step(every, at(6, 0, 17, 1234), true);
    EXPECT_EQ(any.step(every, at(1.0f, 0, 17, 1234), true), 3);
}

TEST(Spots, OverlappingSpotsFireOneAtATime) {
    const std::vector<SpotShape> two{{1, 0, 0, 0, 0, 0, 2.0f, 3.0f}, {2, 0.5f, 0, 0, 0, 0, 2.0f, 3.0f}};
    SpotWatch watch;
    watch.step(two, at(8), true);
    EXPECT_EQ(watch.step(two, at(1.0f), true), 1);
    EXPECT_EQ(watch.step(two, at(1.0f), true), -1);  // the other one was entered too: no second window
}

TEST(Spots, UnchangedMeansTheSameSpot) {
    SpotWatch watch;
    EXPECT_FALSE(watch.unchanged(at(1)));
    watch.step(kOne, at(1), true);
    EXPECT_TRUE(watch.unchanged(at(1)));
    EXPECT_FALSE(watch.unchanged(at(2)));
    EXPECT_FALSE(watch.unchanged(at(1, 0, 3)));
}

TEST(Spots, TheLabelNamesThePlaceAndWhatItDoes) {
    const std::string text = spotText("Central", "Párate aquí");
    EXPECT_NE(text.find("Central\n"), std::string::npos);
    EXPECT_NE(text.find("Párate aquí"), std::string::npos);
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

TEST(Offers, DistanceAndTimeReadEasily) {
    EXPECT_EQ(distanceText(850), "850 m");
    EXPECT_EQ(distanceText(1234), "1,2 km");
    EXPECT_EQ(distanceText(2960), "3,0 km");
    EXPECT_EQ(clockText(205), "3:25");
    EXPECT_EQ(clockText(60), "1:00");
    EXPECT_EQ(clockText(-4), "0:00");
}

TEST(Offers, EachCardSaysKindDestinationDistanceAndPay) {
    const OfferInfo urgent{"urgent", "Urgente", {"Plaza Mayor"}, 850, 120};
    EXPECT_EQ(offerDetail(urgent), "Plaza Mayor - 850 m");
    EXPECT_EQ(offerRow(urgent), "Urgente: Plaza Mayor - 850 m - $120");
    const OfferInfo route{"route", "Ruta de tres paradas", {"A", "B", "C"}, 2100, 300};
    EXPECT_EQ(offerDetail(route), "A y 2 más - 2,1 km");
    EXPECT_FALSE(kindNote("urgent").empty());
    EXPECT_FALSE(kindNote("fragile").empty());
    EXPECT_FALSE(kindNote("route").empty());
    EXPECT_TRUE(kindNote("normal").empty());
}

TEST(Offers, TheOrderTextFitsEveryKindTheBackendSends) {
    const std::string normal = orderText("normal", "Calle Uno", 80, 1, 1, 0);
    EXPECT_NE(normal.find("Entrega en Calle Uno"), std::string::npos);
    EXPECT_NE(normal.find("$80"), std::string::npos);
    const std::string urgent = orderText("urgent", "Calle Uno", 80, 1, 1, 205);
    EXPECT_NE(urgent.find("3:25"), std::string::npos);
    EXPECT_NE(orderText("urgent", "Calle Uno", 80, 1, 1, 0).find("ya se acabó"), std::string::npos);
    EXPECT_NE(orderText("fragile", "Calle Uno", 80, 1, 1, 0).find("frágil"), std::string::npos);
    const std::string route = orderText("route", "Calle Uno", 300, 1, 3, 0);
    EXPECT_NE(route.find("Parada 1 de 3"), std::string::npos);
    for (const char* kind : {"normal", "urgent", "fragile", "route"}) {
        EXPECT_LE(orderText(kind, "Una calle bastante larga de la ciudad", 99999, 3, 3, 3599).size(), 140u) << kind;
    }
}

TEST(ShopCounters, OnlyInteriorsWithAReliablePositionHaveOne) {
    for (const int interior : {17, 11, 10, 5}) {
        const auto* counter = counterOf(interior);
        ASSERT_NE(counter, nullptr) << interior;
        EXPECT_GT(counter->z, 990.0f);  // inside the interiors' own height range
    }
    EXPECT_EQ(counterOf(15), nullptr);  // clothes: no counter known, a tap inside stays
    EXPECT_EQ(counterOf(1), nullptr);
    EXPECT_EQ(counterOf(0), nullptr);
}

TEST(ShopCounters, AreAWalkAwayFromWhereTheDoorBringsYouIn) {
    // The entrance of each interior (backend/src/world/interiors.ts) must not already be on the counter.
    struct Entry {
        int interior;
        float x, y;
    };
    for (const Entry e : {Entry{17, -25.88f, -185.87f}, Entry{11, 502.33f, -67.75f}, Entry{10, 362.84f, -75.08f},
                          Entry{5, 372.35f, -133.32f}}) {
        const auto* counter = counterOf(e.interior);
        ASSERT_NE(counter, nullptr);
        const float dx = counter->x - e.x, dy = counter->y - e.y;
        EXPECT_GT(dx * dx + dy * dy, 3.0f * 3.0f) << e.interior;
    }
}

TEST(Layout, TheDepotWindowKeepsClearOfWhatIsOnScreenAndHoldsThreeCards) {
    using namespace rp::domain::screen;
    for (const Rect other : {kChat, kNativeHud, kRadar, kMoneyDelta, kXpBar, kFeed, kHint, kNotice, kZone, kSkill}) {
        EXPECT_FALSE(intersect(kDepot, other));
    }
    EXPECT_TRUE(inside(kDepot, Rect{0, 0, 640, 448}));
    for (std::size_t i = 0; i < 3; ++i) {
        EXPECT_TRUE(inside(offerCard(i), kDepot)) << i;
        if (i > 0) EXPECT_FALSE(intersect(offerCard(i), offerCard(i - 1))) << i;
    }
    EXPECT_LE(DrawBudget::kOffers, DrawBudget::kBoardWindow + DrawBudget::kBoardHeader + DrawBudget::kBoardCards);
}
