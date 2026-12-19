#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "domain/board_text.hpp"
#include "domain/feed_model.hpp"
#include "fixtures/real_texts.hpp"
#include "domain/key_hint.hpp"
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
        {"skill", kSkill},
    };
    for (std::size_t i = 0; i < together.size(); ++i) {
        for (std::size_t j = i + 1; j < together.size(); ++j) {
            EXPECT_FALSE(intersect(together[i].at, together[j].at)) << together[i].name << " / " << together[j].name;
        }
    }
}

TEST(Layout, TheConversationLeavesRoomForTheGameAndForTheFeed) {
    for (const auto& other : std::vector<Named>{{"chat", kChat}, {"native", kNativeHud}, {"radar", kRadar},
                                                {"delta", kMoneyDelta}, {"xp", kXpBar}, {"feed", kFeed},
                                                {"hint", kHint}, {"notice", kNotice}, {"zone", kZone}, {"skill", kSkill}}) {
        EXPECT_FALSE(intersect(kTalk, other.at)) << other.name;
    }
    EXPECT_TRUE(inside(kTalk, Rect{0, 0, 640, 448}));
}

TEST(Layout, TheBoardLeavesRoomForTheGameAndForTheFeed) {
    for (const auto& other : std::vector<Named>{{"chat", kChat}, {"native", kNativeHud}, {"radar", kRadar},
                                                {"delta", kMoneyDelta}, {"xp", kXpBar}, {"feed", kFeed},
                                                {"hint", kHint}, {"notice", kNotice}, {"zone", kZone}, {"skill", kSkill}}) {
        EXPECT_FALSE(intersect(kBoard, other.at)) << other.name;
    }
}

TEST(Layout, EverythingIsOnTheCanvas) {
    const Rect canvas{0, 0, 640, 448};
    for (const Rect r : {kChat, kNativeHud, kRadar, kMoneyDelta, kXpBar, kFeed, kBoard, kHint, kNotice, kZone, kSkill}) {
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

namespace {

std::size_t chars(const std::string& text) {
    std::size_t n = 0;
    for (unsigned char c : text) n += (c & 0xC0) != 0x80;
    return n;
}

}  // namespace

// These measure the strings the backend really has (fixtures/real_texts.hpp, written from its
// catalogues), as they are before anything is cut, and fail if one needs to be cut.
TEST(Layout, EveryRealCardFitsItsTwoLinesWithoutCuttingAnything) {
    constexpr float kInner = 138.0f;
    for (const auto& card : rp::fixtures::kCards) {
        const std::string title = card.title, text = card.text;
        EXPECT_LE(chars(title), kCardTitleChars) << title;
        EXPECT_LE(textWidth(chars(title), kCardTitleSize), kInner) << title;
        const auto lines = cardLines(text);
        EXPECT_LE(lines.size(), kCardLines) << text;
        std::string joined;
        for (const auto& line : lines) {
            EXPECT_LE(textWidth(chars(line), kCardTextSize), kInner) << line;
            joined += (joined.empty() ? "" : " ") + line;
        }
        std::string single;  // the card breaks lines between words: runs of spaces become one
        for (char c : text) {
            if (c == ' ' && !single.empty() && single.back() == ' ') continue;
            single += c;
        }
        EXPECT_EQ(joined, single) << "the card cuts: " << text;
    }
}

TEST(Layout, EveryRealErrandFitsItsBoardCardWithoutCuttingAnything) {
    for (const auto& e : rp::fixtures::kErrands) {
        EXPECT_LE(chars(e.neighbour), rp::domain::board::kNameChars) << e.neighbour;
        EXPECT_LE(textWidth(chars(e.neighbour), 0.8f), 96.0f) << e.neighbour;
        EXPECT_LE(chars(e.title), rp::domain::board::kTitleChars) << e.title;
        EXPECT_LE(textWidth(chars(e.title), 0.8f), 96.0f) << e.title;
        const auto step = wrap(e.step, rp::domain::board::kStepChars);
        EXPECT_LE(step.size(), 2u) << e.step;
        for (const auto& line : step) EXPECT_LE(textWidth(chars(line), 0.8f), 130.0f) << line;
        const std::string hint = e.hint;
        EXPECT_LE(chars(hint), rp::domain::board::kStepChars) << hint;
        EXPECT_LE(textWidth(chars(hint), 0.75f), 130.0f) << hint;
    }
}

TEST(Layout, EverythingANeighbourSaysFitsTheConversation) {
    for (const auto& line : rp::fixtures::kSpeech) {
        const auto lines = wrap(line.text, rp::domain::board::kSpeechChars);
        EXPECT_LE(lines.size(), line.page == 0 ? 2u : 5u) << line.text;
        for (const auto& l : lines) EXPECT_LE(textWidth(chars(l), 0.9f), kTalk.w - 20.0f) << l;
    }
    // Greeting: up to three of them (two lines each); errand page: the longest plus a weather line.
    EXPECT_LE(3 * 2u, rp::domain::board::kSpeechLines);
    EXPECT_LE(5u + 1u, rp::domain::board::kSpeechLines);
}

TEST(Layout, ShortTextsOfTheScreenFit) {
    EXPECT_LE(textWidth(6, 1.0f), kMoneyDelta.w);  // "+$1250"
    EXPECT_LE(textWidth(40, 1.15f), kNotice.w - 8.0f);
    EXPECT_LE(textWidth(30, 1.0f), kHint.w - 40.0f);
    // With "mantén: más" the label is shorter and the note sits to its right, inside the box.
    EXPECT_LE(20.0f + textWidth(rp::domain::kHintCharsMore, 1.0f), rp::domain::kHintMoreOffset);
    EXPECT_LE(rp::domain::kHintMoreOffset + textWidth(11, rp::domain::kHintMoreSize), kHint.w - 4.0f);
    EXPECT_LE(textWidth(36, 0.95f), kZone.w - 4.0f);
    EXPECT_LE(textWidth(14, 0.8f), kXpBar.w);  // "Nivel 12  +120"
    // A proposal line and what stands to its right (distance and pay) never meet.
    EXPECT_LT(7.0f + textWidth(rp::domain::board::kProposalChars, 1.0f) + textWidth(14, 0.75f), 262.0f);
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
