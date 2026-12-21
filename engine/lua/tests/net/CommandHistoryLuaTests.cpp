#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::net {

// A script keeps the commands of the players of a match by step, reads the predictions of the steps that wait for a player and finds the step that a late command contradicts.
class CommandHistoryLuaTest : public ::testing::Test {
  protected:
    test::LuaFixture fixture;
};

TEST_F(CommandHistoryLuaTest, PredictsCommandsAndFindsTheStepOfALateOne) {
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        history = net.newCommandHistory({players = 2, steps = 8, commandSize = 4})
        history:add(1, 0, 'ab')
        sent, sentConfirmed = history:get(1, 0)
        missing, missingConfirmed = history:get(2, 0)
        predicted, predictedConfirmed = history:get(1, 2)
        history:add(1, 2, 'cd')
        mismatch = history:takeMismatch()
        none = history:takeMismatch()
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return sent .. ' ' .. tostring(sentConfirmed) .. ' [' .. missing .. '] ' .. tostring(missingConfirmed) .. ' ' .. predicted .. ' ' .. tostring(predictedConfirmed)"), "ab true [] false ab false");
    EXPECT_EQ(fixture.lua("return mismatch .. ' ' .. tostring(none) .. ' ' .. history.players .. ' ' .. history.unconfirmedStep .. ' ' .. history.firstStep"), "2 nil 2 0 0");
}

TEST_F(CommandHistoryLuaTest, RefusesPlayersAndCommandsThatItDoesNotTake) {
    fixture.runLua("net = require('haylen.net') history = net.newCommandHistory({players = 2, commandSize = 4})");

    EXPECT_NE(fixture.lua("net.newCommandHistory({players = 0})").find("A command history takes from 1 to 64 players, and 0 is not."), std::string::npos);
    EXPECT_NE(fixture.lua("net.newCommandHistory({size = 2})").find(R"(Unknown option "size".)"), std::string::npos);
    EXPECT_NE(fixture.lua("history:add(3, 0, 'x')").find("The command history has 2 players, so it has no player 3."), std::string::npos);
    EXPECT_NE(fixture.lua("history:add(1, 0, 'xyzzy')").find("The command of player 1 holds 5 bytes, and the command history takes at most 4."), std::string::npos);
    EXPECT_NE(fixture.lua("history:get(0, 1)").find("players count from 1"), std::string::npos);
}

} // namespace haylen::lua::net
