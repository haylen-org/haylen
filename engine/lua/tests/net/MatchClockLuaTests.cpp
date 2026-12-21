#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::net {

// A script numbers the steps of a match with the clock of the match and follows its authority through the answers to its pings.
class MatchClockLuaTest : public ::testing::Test {
  protected:
    test::LuaFixture fixture;
};

TEST_F(MatchClockLuaTest, RunsTheStepsOfAMatchAndFollowsItsAuthorityFromLua) {
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        authority = net.newMatchClock({stepRate = 50})
        player = net.newMatchClock({stepRate = 50, lead = 2, minInputDelay = 1, maxInputDelay = 4})
        ran = authority:advance(0.05)
        player:advance(0.1)
        authority:advance(0.05)
        player:addSample(0.04, authority.preciseStep)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return ran .. ' ' .. authority.step .. ' ' .. authority.stepRate .. ' ' .. tostring(authority.synced)"), "2 5 50.0 false");
    EXPECT_EQ(fixture.lua("return tostring(player.synced) .. ' ' .. player.resyncs .. ' ' .. player.speed"), "true 1 1.0");
    EXPECT_EQ(fixture.lua("return string.format('%.2f %.2f %.3f', player.time, player.roundTrip, player.preciseStep)"), "0.10 0.06 8.500");
    EXPECT_EQ(fixture.lua("return player.step .. ' ' .. player.inputDelay .. ' ' .. player.inputStep .. ' ' .. string.format('%.1f', player.alpha)"), "8 2 10 0.5");
}

TEST_F(MatchClockLuaTest, RefusesWrongOptionsTimesAndSamples) {
    fixture.runLua("net = require('haylen.net') clock = net.newMatchClock() clock:advance(1)");

    EXPECT_NE(fixture.lua("net.newMatchClock({rate = 30})").find(R"(Unknown option "rate".)"), std::string::npos);
    EXPECT_NE(fixture.lua("net.newMatchClock({minInputDelay = 3, maxInputDelay = 2})").find("The least delay of the input of a match clock is at most its largest delay."), std::string::npos);
    EXPECT_NE(fixture.lua("clock:advance(-1)").find("A match clock advances by a finite time of 0 seconds or more."), std::string::npos);
    EXPECT_NE(fixture.lua("clock:addSample(2, 10)").find("A sample of a match clock answers a ping sent between 0 and the 1 seconds of the clock, and 2 is not."), std::string::npos);
}

} // namespace haylen::lua::net
