#include <gtest/gtest.h>

#include "domain/guide.hpp"
#include "domain/help.hpp"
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

TEST(HelpTest, TipsFollowWhereSomeoneIs) {
    using rp::domain::tipFor;
    EXPECT_NE(tipFor({false, false, false, "Muelle de pesca"}).find("pescar"), std::string_view::npos);
    EXPECT_NE(tipFor({false, true, true, ""}).find("tienda"), std::string_view::npos);
    EXPECT_NE(tipFor({false, false, true, ""}).find("salir"), std::string_view::npos);
    EXPECT_NE(tipFor({}).find("GPS"), std::string_view::npos);
}

TEST(HelpTest, ReadsQuestions) {
    EXPECT_EQ(rp::domain::parseQuestion("/duda  cómo pesco"), "cómo pesco");
    EXPECT_EQ(rp::domain::parseQuestion("/duda"), "");
    EXPECT_FALSE(rp::domain::parseQuestion("/dudas"));
}
