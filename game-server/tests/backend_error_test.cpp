#include "domain/backend_error.hpp"

#include <gtest/gtest.h>

using namespace rp::domain;

TEST(BackendErrorTest, OnlySilenceMeansTheBackendIsDown) {
    EXPECT_TRUE(meansBackendDown(14));   // UNAVAILABLE
    EXPECT_TRUE(meansBackendDown(4));    // DEADLINE_EXCEEDED
    EXPECT_FALSE(meansBackendDown(2));   // UNKNOWN: an exception in a handler
    EXPECT_FALSE(meansBackendDown(13));  // INTERNAL
}

TEST(BackendErrorTest, SurvivesBeingCaughtAsAnyException) {
    const auto caught = [](auto error) {
        try {
            throw error;
        } catch (const std::exception& e) {
            return backendDown(e);
        }
    };
    EXPECT_TRUE(caught(BackendError("x", true)));
    EXPECT_FALSE(caught(BackendError("x", false)));
    EXPECT_FALSE(caught(std::runtime_error("x")));
}

TEST(BackendErrorTest, AFailedActionKeepsThePlayerOnlyInTheWorld) {
    EXPECT_FALSE(mustLeave(false, true));
    EXPECT_TRUE(mustLeave(true, true));
    EXPECT_TRUE(mustLeave(false, false));  // logging in or loading the character
    EXPECT_TRUE(mustLeave(true, false));
}
