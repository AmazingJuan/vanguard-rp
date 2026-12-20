#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "domain/board_text.hpp"
#include "domain/feed_model.hpp"
#include "fixtures/real_texts.hpp"
#include "domain/key_hint.hpp"
#include "domain/item.hpp"
#include "domain/layout.hpp"
#include "domain/vehicle.hpp"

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

TEST(Layout, TheCrateWindowHoldsItsPartsAndLeavesTheGameAlone) {
    for (const auto& other : std::vector<Named>{{"chat", kChat}, {"native", kNativeHud}, {"radar", kRadar},
                                                {"feed", kFeed}, {"hint", kHint}, {"notice", kNotice}, {"skill", kSkill}}) {
        EXPECT_FALSE(intersect(kCrate, other.at)) << other.name;
    }
    const std::vector<Rect> parts{kCratePortrait, crateWide(0), crateReason(0), crateWide(1), crateReason(1), crateCarry()};
    for (std::size_t i = 0; i < parts.size(); ++i) {
        EXPECT_TRUE(inside(parts[i], kCrate)) << i;
        for (std::size_t j = i + 1; j < parts.size(); ++j) EXPECT_FALSE(intersect(parts[i], parts[j])) << i << " / " << j;
    }
    for (std::size_t row = 0; row < 2; ++row) {
        EXPECT_FALSE(intersect(crateButton(row, 0), crateButton(row, 1)));
        for (std::size_t column = 0; column < 2; ++column) EXPECT_TRUE(inside(crateButton(row, column), crateWide(row)));
    }
    EXPECT_LE(textWidth(std::string("Meter todos").size(), 1.05f), crateButton(1, 1).w);
    EXPECT_LE(textWidth(std::string("Solo se puede llevar un arma larga").size(), 0.85f), crateReason(0).w);
    EXPECT_LE(textWidth(kCrateReasonChars, 0.85f), crateReason(0).w);
}

TEST(Layout, EverythingIsOnTheCanvas) {
    const Rect canvas{0, 0, 640, 448};
    for (const Rect r : {kChat, kNativeHud, kRadar, kMoneyDelta, kXpBar, kFeed, kPersonal, kHint, kNotice, kZone, kSkill}) {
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
    EXPECT_LE(textWidth(36, 0.95f), kZone.w - 4.0f);
    EXPECT_LE(textWidth(14, 0.8f), kXpBar.w);  // "Nivel 12  +120"
    // A proposal line and what stands to its right (distance and pay) never meet.
    EXPECT_LT(7.0f + textWidth(rp::domain::board::kProposalChars, 1.0f) + textWidth(14, 0.75f), 262.0f);
}

TEST(Layout, TheWorstCaseStaysFarBelowWhatThePlayerCanHave) {
    EXPECT_LE(DrawBudget::total(), DrawBudget::kCeiling);
    EXPECT_LT(DrawBudget::total() * 2, DrawBudget::kLimit + 10);
}

TEST(Layout, TheNWindowLeavesRoomForTheGame) {
    const Rect canvas{0, 0, 640, 448};
    EXPECT_TRUE(inside(kPersonal, canvas));
    for (const Rect other : {kChat, kNativeHud, kRadar}) EXPECT_FALSE(intersect(kPersonal, other));
    EXPECT_TRUE(inside(kContent, kPersonal));
}

TEST(Layout, TheTabsFitTheFrameAndNeitherMeetOneAnotherNorTheContent) {
    const Rect titleBar{kPersonal.x, kPersonal.y, kPersonal.w, 20.0f};
    for (std::size_t i = 0; i < kTabsMax; ++i) {
        const Rect t = personalTab(i);
        EXPECT_TRUE(inside(t, kPersonal)) << i;
        EXPECT_FALSE(intersect(t, titleBar)) << i;
        EXPECT_FALSE(intersect(t, kContent)) << i;
        for (std::size_t j = 0; j < i; ++j) EXPECT_FALSE(intersect(t, personalTab(j))) << i << "," << j;
    }
    // Same frame for every section: the longest tab fits, and so does the content below.
    EXPECT_LE(textWidth(9, 1.05f), kTabWidth);  // "Vehículos"
    EXPECT_GE(kContent.y, personalTab(0).y + personalTab(0).h);
}

TEST(Layout, TheCardsTheSideColumnAndTheSectionStayInsideTheContent) {
    EXPECT_TRUE(inside(kGrid, kContent));
    EXPECT_TRUE(inside(kSide, kContent));
    EXPECT_FALSE(intersect(kGrid, kSide));
    // Eight cards (4 x 2, as the grid draws them) are exactly the grid.
    const Rect last = gridCell({kGrid.x, kGrid.y, 76.0f, 62.0f}, 7, 4, 6.0f);
    EXPECT_TRUE(inside(last, kGrid));
    EXPECT_TRUE(inside(gridCell({kGrid.x, kGrid.y, 76.0f, 62.0f}, 0, 4, 6.0f), kGrid));
    for (std::size_t i = 0; i < kHereMax; ++i) {
        const Rect b = hereButton(i);
        EXPECT_TRUE(inside(b, kContent)) << i;
        EXPECT_FALSE(intersect(b, kGrid)) << i;
        EXPECT_GT(b.y, kPersonal.y + kHereLabelY + 9.0f) << i;
        for (std::size_t j = 0; j < i; ++j) EXPECT_FALSE(intersect(b, hereButton(j))) << i << "," << j;
    }
    EXPECT_LE(textWidth(kHereChars, 1.05f), hereButton(0).w);
    // The rows of money and help are inside the frame, apart, and the last one still fits.
    for (std::size_t i = 0; i < kListRows; ++i) {
        EXPECT_TRUE(inside(listRow(i), kContent)) << i;
        if (i) EXPECT_FALSE(intersect(listRow(i), listRow(i - 1))) << i;
    }
}

TEST(Layout, TheBagFitsTheContentAndNothingOverlaps) {
    std::vector<Rect> all{kBagPage, kBagHint, kBagSlots};
    for (std::size_t i = 0; i < 3; ++i) all.push_back(bagMode(i));
    for (std::size_t i = 0; i < kBagCards; ++i) all.push_back(bagCard(i));
    for (std::size_t i = 0; i < all.size(); ++i) {
        EXPECT_TRUE(inside(all[i], kContent)) << i;
        EXPECT_LE(all[i].y + all[i].h, kPersonal.y + kHereLabelY) << i;
        for (std::size_t j = 0; j < i; ++j) EXPECT_FALSE(intersect(all[i], all[j])) << i << "," << j;
    }
    // The strip of names is the foot of its own row of cards.
    for (std::size_t row = 0; row < 2; ++row) {
        EXPECT_FLOAT_EQ(bagNames(row).y + bagNames(row).h, bagCard(row * 5).y + bagCard(row * 5).h);
        EXPECT_TRUE(inside(bagNames(row), kContent));
    }
    EXPECT_LE(DrawBudget::kBagBody, DrawBudget::kBoardBody);
    EXPECT_LE(textWidth(kBagChars, 0.85f), bagCard(0).w);
    EXPECT_LE(textWidth(std::string("Huecos 10/10").size(), 0.9f), kBagSlots.w);
    for (const auto mode : {rp::domain::BagMode::Use, rp::domain::BagMode::Give, rp::domain::BagMode::Drop}) {
        EXPECT_LE(textWidth(std::string(rp::domain::bagHint(mode)).size(), 0.9f), kBagHint.w);
    }
}

TEST(Bag, TheCornerOfACardSaysHowManyAndWhatIsInTheHand) {
    rp::domain::Item item;
    item.quantity = 1;
    EXPECT_EQ(rp::domain::bagCaption(item), "");
    item.held = true;
    EXPECT_EQ(rp::domain::bagCaption(item), "EN MANO");
    item.quantity = 3;
    EXPECT_EQ(rp::domain::bagCaption(item), "EN MANO x3");
    item.held = false;
    EXPECT_EQ(rp::domain::bagCaption(item), "x3");
    item = {};
    item.quantity = 1;
    item.held = true;
    item.detail = "150 balas";
    EXPECT_EQ(rp::domain::bagCaption(item), "EN MANO 150 balas");
    EXPECT_LE(textWidth(rp::domain::bagCaption(item).size(), 0.9f), bagCard(0).w - 4.0f);
}

TEST(Layout, TheBoardKeepsInsideTheSharedFrame) {
    // Its own layout hangs from kBoardShift below the window's top and is 216 tall.
    EXPECT_GE(kPersonal.y + kBoardShift + 25.0f, kContent.y);
    EXPECT_LE(kBoardShift + 216.0f, kPersonal.h);
}

TEST(Layout, EverySectionOfTheNWindowFitsTheDrawBudget) {
    const int others = DrawBudget::kFeedCards + DrawBudget::kXp + DrawBudget::kDelta + DrawBudget::kZoneColumn +
                       DrawBudget::kSkillBar + DrawBudget::kHints + DrawBudget::kNotices;
    for (const int body : {DrawBudget::kBagBody, DrawBudget::kGpsBody, DrawBudget::kBoardBody,
                           DrawBudget::kMoneyBody, DrawBudget::kHelpBody, DrawBudget::kVehicleBody,
                           DrawBudget::kVehiclesBody}) {
        EXPECT_LE(DrawBudget::kFrame + body, DrawBudget::kPersonal);
    }
    EXPECT_LE(DrawBudget::kPersonal + others, DrawBudget::kCeiling);
}

TEST(Layout, TheVehicleSectionKeepsTheSixTabsAndTheBodyBudget) {
    EXPECT_EQ(kTabsMax, 6u);  // "Vehículo" replaces "Vehículos": no seventh tab
    EXPECT_LE(DrawBudget::kVehicleBody, DrawBudget::kBoardBody);
    EXPECT_LE(DrawBudget::kVehiclesBody, DrawBudget::kBoardBody);
    // Twelve buttons, two draws each, a bar of two, a portrait and a line of reason: counted, not guessed.
    EXPECT_EQ(DrawBudget::kVehicleBody, 1 + 10 + 1 + static_cast<int>(kVehicleButtons) * 2);
}

TEST(Layout, TheVehicleCardFitsTheContentAndNothingOverlaps) {
    std::vector<Rect> all{vehiclePortrait(), vehicleFacts(), vehicleReason()};
    for (std::size_t i = 0; i < kVehicleButtons; ++i) all.push_back(vehicleButton(i));
    for (std::size_t i = 0; i < all.size(); ++i) {
        EXPECT_TRUE(inside(all[i], kContent)) << i;
        for (std::size_t j = 0; j < i; ++j) EXPECT_FALSE(intersect(all[i], all[j])) << i << "," << j;
    }
    // The reason sits between the second row and the third.
    EXPECT_GE(vehicleReason().y, vehicleButton(4).y + vehicleButton(4).h);
    EXPECT_LE(vehicleReason().y + vehicleReason().h, vehicleButton(8).y);
}

TEST(Layout, EveryLabelOfTheVehicleCardFitsItsButton) {
    using rp::domain::VehicleAction;
    for (const VehicleAction a : {VehicleAction::Lock, VehicleAction::Unlock, VehicleAction::Trunk,
                                  VehicleAction::Refuel, VehicleAction::Repair, VehicleAction::GiveKey,
                                  VehicleAction::ChangeLocks, VehicleAction::Sell}) {
        const std::string label = rp::domain::vehicleButtonLabel({a, 99999});  // the dearest price still fits
        EXPECT_LE(textWidth(label.size(), 1.05f), vehicleButton(0).w) << label;
    }
    for (const auto part : {rp::domain::Part::Engine, rp::domain::Part::Lights, rp::domain::Part::Bonnet}) {
        EXPECT_LE(textWidth(rp::domain::partLabel(part, true).size(), 1.05f), vehicleButton(0).w);
    }
    EXPECT_LE(textWidth(std::string("Marcar en GPS").size(), 1.05f), vehicleButton(0).w);
    EXPECT_LE(textWidth(std::string("Mis vehículos >").size(), 1.05f), vehicleButton(0).w);
    // The longest reason of the backend, on its line (0.95 high).
    EXPECT_LE(textWidth(std::string("Lleva el vehículo a una gasolinera").size(), 0.95f), vehicleReason().w);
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
