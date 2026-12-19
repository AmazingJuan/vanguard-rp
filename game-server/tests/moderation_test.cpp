#include <gtest/gtest.h>

#include "domain/moderation_command.hpp"

using rp::domain::ModerationAction;
using rp::domain::parseModerationCommand;

TEST(ModerationCommands, ReadsNamesNumbersAndReasons) {
    const auto ban = parseModerationCommand("/bannick Ana_Prueba 24 usa trampas");
    ASSERT_TRUE(ban && ban->complete);
    EXPECT_EQ(ban->action, ModerationAction::Ban);
    EXPECT_EQ(ban->name, "Ana_Prueba");
    EXPECT_EQ(ban->number, 24);
    EXPECT_EQ(ban->reason, "usa trampas");
    EXPECT_TRUE(parseModerationCommand("/reportar 3 me persigue")->complete);
}

TEST(ModerationCommands, IncompleteOnesAreNoticedAndOthersIgnored) {
    EXPECT_FALSE(parseModerationCommand("/reportar 3")->complete);
    EXPECT_FALSE(parseModerationCommand("/rango Ana")->complete);
    EXPECT_FALSE(parseModerationCommand("/me saluda"));
    EXPECT_TRUE(parseModerationCommand("/reglas")->complete);
    EXPECT_FALSE(parseModerationCommand("/bug")->complete);
}
