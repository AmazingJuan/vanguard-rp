#include <gtest/gtest.h>

#include "domain/guide.hpp"
#include "domain/hud_text.hpp"

using rp::domain::GuideStep;

TEST(GuideTest, EveryObjectiveFitsOnScreen) {
    for (const auto step : {GuideStep::Speak, GuideStep::Depot, GuideStep::Deliver}) {
        for (const bool carrying : {false, true}) {
            const auto text = rp::domain::guideText(step, carrying);
            EXPECT_LE(rp::domain::plainText(text.objective).size(), 36u) << text.objective;
            EXPECT_LE(rp::domain::plainText(text.how).size(), 144u) << text.how;
        }
    }
    EXPECT_TRUE(rp::domain::guideText(GuideStep::Done, false).objective.empty());
}
