#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "domain/feed_model.hpp"
#include "domain/layout.hpp"

using namespace rp::domain;
using namespace rp::domain::screen;

namespace {

struct Named {
    const char* name;
    Rect at;
};

}  // namespace

TEST(Layout, WhatCanBeOnScreenTogetherDoesNotOverlap) {
    const std::vector<Named> together{
        {"chat", kChat},       {"native", kNativeHud}, {"radar", kRadar},   {"delta", kMoneyDelta},
        {"xp", kXpBar},        {"feed", kFeed},        {"hint", kHint},     {"notice", kNotice},
        {"zone", kZone},
    };
    for (std::size_t i = 0; i < together.size(); ++i) {
        for (std::size_t j = i + 1; j < together.size(); ++j) {
            EXPECT_FALSE(intersect(together[i].at, together[j].at)) << together[i].name << " / " << together[j].name;
        }
    }
}

TEST(Layout, TheBoardLeavesRoomForTheGameAndForTheFeed) {
    for (const auto& other : std::vector<Named>{{"chat", kChat}, {"native", kNativeHud}, {"radar", kRadar},
                                                {"delta", kMoneyDelta}, {"xp", kXpBar}, {"feed", kFeed},
                                                {"hint", kHint}, {"notice", kNotice}, {"zone", kZone}}) {
        EXPECT_FALSE(intersect(kBoard, other.at)) << other.name;
    }
}

TEST(Layout, EverythingIsOnTheCanvas) {
    const Rect canvas{0, 0, 640, 448};
    for (const Rect r : {kChat, kNativeHud, kRadar, kMoneyDelta, kXpBar, kFeed, kBoard, kHint, kNotice, kZone}) {
        EXPECT_TRUE(inside(r, canvas));
    }
}

TEST(Layout, ACardComingInStaysInsideTheCanvasAndSlotsDoNotTouch) {
    for (int step = 0; step <= 3; ++step) {
        for (std::size_t slot = 0; slot < kMaxCards; ++slot) {
            Rect card = feedCard(slot, enterShift(step));
            EXPECT_LE(card.x + card.w, 640.0f + 0.1f) << "slot " << slot << " step " << step;
            if (slot > 0) EXPECT_FALSE(intersect(card, feedCard(slot - 1, enterShift(step))));
        }
    }
    EXPECT_TRUE(inside(feedCard(2), kFeed));
    EXPECT_FALSE(intersect(feedCard(0), kXpBar));
}

TEST(Layout, TheLongestRealTextsFit) {
    // The longest the backend allows (checked there): title 24, step 28, notices
    // "Encargo cumplido" with "title  +$260", neighbour names of 11.
    constexpr float kCardInner = 138.0f;
    EXPECT_LE(textWidth(20, 0.95f), kCardInner);   // title of a card of the feed
    EXPECT_LE(textWidth(31, 0.85f), kCardInner);   // text of a card: 24-letter title, two spaces, +$260
    EXPECT_LE(textWidth(6, 1.0f), kMoneyDelta.w);  // "+$1250"
    EXPECT_LE(textWidth(24, 0.8f), 100.0f);        // title of an errand next to its portrait
    EXPECT_LE(textWidth(28, 0.8f), 132.0f);        // step of an errand under it
    EXPECT_LE(textWidth(13, 0.8f), 100.0f);        // "Profe Iván" and "Doña Marta"
    EXPECT_LE(textWidth(40, 1.15f), kNotice.w - 8.0f);
    EXPECT_LE(textWidth(30, 1.0f), kHint.w - 40.0f);
    EXPECT_LE(textWidth(36, 0.95f), kZone.w - 4.0f);
    EXPECT_LE(textWidth(14, 0.8f), kXpBar.w);      // "Nivel 12  +120"
}

TEST(Layout, TheWorstCaseStaysFarBelowWhatThePlayerCanHave) {
    EXPECT_LE(DrawBudget::total(), DrawBudget::kCeiling);
    EXPECT_LT(DrawBudget::total() * 2, DrawBudget::kLimit + 10);
}

TEST(Feed, ThreeAtOnceTheRestInTurnAndLevelUpsFirst) {
    FeedQueue feed;
    for (int i = 0; i < 5; ++i) feed.push({NoteKind::Info, "n" + std::to_string(i), ""});
    EXPECT_TRUE(feed.tick(0));
    EXPECT_EQ(feed.shown().size(), 3u);
    EXPECT_EQ(feed.waiting(), 2u);
    feed.push({NoteKind::Level, "up", ""});
    EXPECT_FALSE(feed.tick(1000)) << "nothing changed yet";
    EXPECT_TRUE(feed.tick(5000));
    EXPECT_EQ(feed.shown().front().card.title, "up");
    EXPECT_EQ(feed.shown().size(), 3u);
    EXPECT_TRUE(feed.tick(10000));
    EXPECT_TRUE(feed.idle());
    EXPECT_FALSE(feed.tick(15000));
}

TEST(Feed, ACardMovesInFewStepsAndThenStopsAnimating) {
    FeedQueue feed;
    feed.push({NoteKind::Money, "a", "b"});
    feed.tick(0);
    EXPECT_TRUE(feed.moving(0));
    EXPECT_EQ(FeedQueue::stepOf(feed.shown().front(), 0), 0);
    EXPECT_EQ(FeedQueue::stepOf(feed.shown().front(), kStepMillis * 2), 2);
    EXPECT_EQ(FeedQueue::stepOf(feed.shown().front(), 10000), 3);
    EXPECT_FALSE(feed.moving(kStepMillis * 3));
    EXPECT_GT(enterShift(0), enterShift(1));
    EXPECT_EQ(enterShift(3), 0.0f);
}

TEST(Feed, TheQueueNeverGrowsWithoutLimit) {
    FeedQueue feed;
    for (int i = 0; i < 40; ++i) feed.push({NoteKind::Info, std::to_string(i), ""});
    EXPECT_LE(feed.waiting(), static_cast<std::size_t>(kQueueLimit));
}

TEST(Feed, TheExperienceBarFillsInSteps) {
    EXPECT_EQ(barFill(20, 60, 0), 20);
    EXPECT_EQ(barFill(20, 60, 2), 40);
    EXPECT_EQ(barFill(20, 60, 4), 60);
    EXPECT_EQ(barFill(90, 100, 4), 100);
    EXPECT_NE(accentOf(NoteKind::Problem), accentOf(NoteKind::Money));
}
