#include <gtest/gtest.h>

#include <chrono>
#include <stdexcept>
#include <string>
#include <thread>

#include "core/async_dispatcher.hpp"
#include "core/player_session.hpp"
#include "core/session_registry.hpp"
#include "domain/systems/chat_system.hpp"
#include "domain/admin_command.hpp"
#include "domain/chat_command.hpp"
#include "domain/money_command.hpp"
#include "domain/text_encoding.hpp"

TEST(PlayerSessionTest, EnforcesValidStateTransitions) {
    rp::core::PlayerSession session(1);
    EXPECT_EQ(session.state(), rp::core::SessionState::Connecting);

    // Cannot jump straight to InGame
    EXPECT_FALSE(session.transitionTo(rp::core::SessionState::InGame));

    EXPECT_TRUE(session.transitionTo(rp::core::SessionState::Authenticating));
    EXPECT_TRUE(session.transitionTo(rp::core::SessionState::CharacterSelect));
    EXPECT_TRUE(session.transitionTo(rp::core::SessionState::LoadingCharacter));
    EXPECT_TRUE(session.transitionTo(rp::core::SessionState::InGame));
    EXPECT_TRUE(session.transitionTo(rp::core::SessionState::Disconnecting));
    EXPECT_FALSE(session.transitionTo(rp::core::SessionState::InGame));
}

TEST(ChatSystemTest, FiltersByDistanceWorldAndInterior) {
    rp::domain::ProximityRecipient sender{1, {100.f, 100.f, 10.f}, 0, 0};
    std::vector<rp::domain::ProximityRecipient> candidates{
        {1, {100.f, 100.f, 10.f}, 0, 0},   // self
        {2, {110.f, 100.f, 10.f}, 0, 0},   // 10m away (in)
        {3, {150.f, 100.f, 10.f}, 0, 0},   // 50m away (out)
        {4, {105.f, 100.f, 10.f}, 1, 0},   // different VW (out)
        {5, {105.f, 100.f, 10.f}, 0, 2},   // different interior (out)
    };

    auto recipients = rp::domain::ChatSystem::filterRecipientsInRange(sender, candidates);
    ASSERT_EQ(recipients.size(), 2u);
    EXPECT_EQ(recipients[0], 1);
    EXPECT_EQ(recipients[1], 2);
}

TEST(AsyncDispatcherTest, RunsWorkOffThreadAndCallbacksOnMainThread) {
    rp::core::AsyncDispatcher dispatcher(2);
    int callbackValue = 0;

    dispatcher.dispatch(
        []() { return 42; },
        [&callbackValue](int val) { callbackValue = val; }
    );

    // Wait briefly until drained
    for (int i = 0; i < 50 && callbackValue == 0; ++i) {
        dispatcher.drain();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    EXPECT_EQ(callbackValue, 42);
}

TEST(AsyncDispatcherTest, ReportsExceptionsInsteadOfTerminating) {
    rp::core::AsyncDispatcher dispatcher(1);
    std::string error;
    bool callbackRan = false;
    dispatcher.onError([&error](const char* what) { error = what; });

    dispatcher.dispatch(
        []() -> int { throw std::runtime_error("boom"); },
        [&callbackRan](int) { callbackRan = true; });

    for (int i = 0; i < 100 && error.empty(); ++i) {
        dispatcher.drain();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    EXPECT_EQ(error, "boom");
    EXPECT_FALSE(callbackRan);
}

TEST(SessionRegistryTest, RejectsRepliesForAPlayerWhoLeft) {
    rp::core::SessionRegistry sessions;
    const auto first = sessions.connect(7);
    ASSERT_NE(sessions.find(first), nullptr);

    sessions.disconnect(7);
    EXPECT_EQ(sessions.find(first), nullptr);

    const auto second = sessions.connect(7);  // the server reuses the playerid
    EXPECT_EQ(sessions.find(first), nullptr);
    EXPECT_NE(sessions.find(second), nullptr);
}

TEST(TextEncodingTest, ConvertsSpanishTextBothWays) {
    const std::string utf8 = "¿Qué tal, señor?";
    const std::string client = "\xBFQu\xE9 tal, se\xF1or?";
    EXPECT_EQ(rp::domain::utf8ToClient(utf8), client);
    EXPECT_EQ(rp::domain::clientToUtf8(client), utf8);
    EXPECT_EQ(rp::domain::utf8ToClient("a €"), "a ?");
}

TEST(ChatCommandTest, ParsesRoleplayCommands) {
    const auto me = rp::domain::parseChatCommand("/me  saluda");
    ASSERT_TRUE(me.has_value());
    EXPECT_EQ(me->type, rp::domain::ChatType::Me);
    EXPECT_EQ(me->text, "saluda");
    EXPECT_TRUE(rp::domain::parseChatCommand("/do")->text.empty());
    EXPECT_FALSE(rp::domain::parseChatCommand("/menu abrir").has_value());
}

TEST(FloodLimiterTest, BlocksBurstsAndRecovers) {
    rp::domain::FloodLimiter limiter;
    const auto start = rp::domain::FloodLimiter::Clock::time_point{std::chrono::hours(1)};
    for (int i = 0; i < 4; ++i) EXPECT_TRUE(limiter.allow(start));
    EXPECT_FALSE(limiter.allow(start));
    EXPECT_TRUE(limiter.allow(start + std::chrono::seconds(1)));
}

TEST(AdminCommandTest, ParsesStaffCommands) {
    const auto ban = rp::domain::parseAdminCommand("/ban 3 24 insultos en el chat");
    ASSERT_TRUE(ban.has_value());
    EXPECT_EQ(ban->targetId, 3);
    EXPECT_EQ(ban->hours, 24);
    EXPECT_EQ(ban->reason, "insultos en el chat");
    EXPECT_EQ(rp::domain::parseAdminCommand("/ir abc")->targetId, -1);
    EXPECT_EQ(rp::domain::parseAdminCommand("/ban 3 motivo")->targetId, -1);
    EXPECT_FALSE(rp::domain::parseAdminCommand("/me saluda").has_value());
}

TEST(MoneyCommandTest, ParsesPayments) {
    const auto pay = rp::domain::parseMoneyCommand("/pagar 2 150");
    ASSERT_TRUE(pay.has_value());
    EXPECT_EQ(pay->targetId, 2);
    EXPECT_EQ(pay->amount, 150);
    EXPECT_EQ(rp::domain::parseMoneyCommand("/pagar 2 -5")->targetId, -1);
    EXPECT_EQ(rp::domain::parseMoneyCommand("/pagar 2")->targetId, -1);
    EXPECT_FALSE(rp::domain::parseMoneyCommand("/me paga").has_value());
}
