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
}  // namespace

TEST(Spots, TheActionIsOfferedOnlyInsideItsRadius) {
    const SpotShape spot{0, 0, 0, 0, 0, 2.0f};
    EXPECT_TRUE(within(spot, at(1.9f)));
    EXPECT_FALSE(within(spot, at(2.1f)));
    EXPECT_FLOAT_EQ(distanceTo(spot, at(1.5f)), 1.5f);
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
    const std::string text = spotText("Central", "[F] Ver pedidos");
    EXPECT_NE(text.find("Central\n"), std::string::npos);
    EXPECT_NE(text.find("[F] Ver pedidos"), std::string::npos);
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
