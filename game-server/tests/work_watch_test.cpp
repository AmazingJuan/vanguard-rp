#include <gtest/gtest.h>

#include "domain/work_text.hpp"
#include "domain/work_watch.hpp"

using namespace rp::domain;
using Seen = WorkWatch::Seen;

namespace {
const Seen kWith{true, true, 0, false}, kAway{true, false, 0, false}, kWrecked{false, true, 0, false};
constexpr std::int64_t kStart = 1'000'000;
}  // namespace

TEST(WorkWatch, FollowsTheRouteAndTheWayBack) {
    WorkWatch watch;
    EXPECT_EQ(watch.look(kWith, kStart), WorkPhase::OnRoute);
    EXPECT_EQ(watch.look({true, true, 1, true}, kStart + 1000), WorkPhase::Returning);
}

TEST(WorkWatch, AnAbandonedVehicleCancelsAfterTheCountdown) {
    WorkWatch watch;
    watch.look(kWith, kStart);
    EXPECT_EQ(watch.look(kAway, kStart), WorkPhase::Abandoned);
    EXPECT_EQ(watch.secondsLeft(kStart), 120);
    EXPECT_EQ(watch.look(kAway, kStart + WorkWatch::kAwayMs - 1), WorkPhase::Abandoned);
    EXPECT_EQ(watch.secondsLeft(kStart + WorkWatch::kAwayMs - 1), 1);
    EXPECT_EQ(watch.look(kAway, kStart + WorkWatch::kAwayMs), WorkPhase::Cancelled);
    EXPECT_EQ(watch.why(), WorkEnd::Abandoned);
}

TEST(WorkWatch, ComingBackStopsTheCountdownAndTheNextOneIsWhole) {
    WorkWatch watch;
    watch.look(kAway, kStart);
    EXPECT_EQ(watch.look({true, true, 0, true}, kStart + 100'000), WorkPhase::Returning);
    watch.look(kAway, kStart + 110'000);
    EXPECT_EQ(watch.secondsLeft(kStart + 110'000), 120);
    EXPECT_EQ(watch.look(kAway, kStart + 130'000), WorkPhase::Abandoned);
}

TEST(WorkWatch, AWreckCancelsAtOnceAndNothingBringsItBack) {
    WorkWatch watch;
    EXPECT_EQ(watch.look(kWrecked, kStart), WorkPhase::Cancelled);
    EXPECT_EQ(watch.why(), WorkEnd::Wrecked);
    EXPECT_EQ(watch.look(kWith, kStart + 1), WorkPhase::Cancelled);
    EXPECT_EQ(watch.why(), WorkEnd::Wrecked);
}

TEST(WorkWatch, SittingInItWithoutFinishingAStopCancels) {
    WorkWatch watch;
    watch.look(kWith, kStart);
    const std::int64_t later = kStart + WorkWatch::kIdleMs - 1;
    EXPECT_EQ(watch.look(kWith, later), WorkPhase::OnRoute);
    EXPECT_EQ(watch.look({true, true, 1, false}, later + 1), WorkPhase::OnRoute);  // a stop starts it over
    EXPECT_EQ(watch.look({true, true, 1, false}, later + WorkWatch::kIdleMs), WorkPhase::OnRoute);
    EXPECT_EQ(watch.look({true, true, 1, false}, later + 1 + WorkWatch::kIdleMs), WorkPhase::Cancelled);
    EXPECT_EQ(watch.why(), WorkEnd::Idle);
}

TEST(WorkWatch, Texts) {
    EXPECT_EQ(countdownText(120), "2:00");
    EXPECT_EQ(countdownText(65), "1:05");
    EXPECT_EQ(countdownText(-3), "0:00");
    EXPECT_EQ(stopName(3, 11, "Hospital", false), "4/10 Hospital");  // the way back is not a stop
    EXPECT_EQ(stopName(10, 11, "Central de trabajo", true), "Vuelve a la central");
}

TEST(Hold, SaysWhatIsLeft) {
    Hold hold;
    EXPECT_EQ(hold.look(true, kStart, 8000), Hold::Step::Started);
    EXPECT_EQ(hold.secondsLeft(kStart, 8000), 8);
    EXPECT_EQ(hold.secondsLeft(kStart + 7001, 8000), 1);
    EXPECT_EQ(hold.secondsLeft(kStart + 9000, 8000), 0);
}
