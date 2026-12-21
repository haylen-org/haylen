#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::core {

// A script adds functions to the stages of the frame, placed among the hooks of the plugins of the engine by their `before` and `after`, which run until their connection disconnects or their owner ends.
class StagesLuaTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("stages = require('haylen.stages') timer = require('haylen.timer') log = {}");
    }

    test::LuaFixture fixture;
};

TEST_F(StagesLuaTest, RunsFunctionsAmongTheHooksOfThePluginsThatTheirOrderNames) {
    // clang-format off
    fixture.runLua(R"(
        owner = {}
        timer.every(0.01, function() log[#log + 1] = 'timer' end)
        stages.add('haylen.stage.update', function() log[#log + 1] = 'after' end, {after = {'haylen.timers'}, owner = owner})
        early = stages.add('haylen.stage.update', function() log[#log + 1] = 'before' end, {before = {'haylen.timers'}})
        stages.add('haylen.stage.fixedUpdate', function(step) fixedStep = step end)
        stages.add('haylen.stage.lateUpdate', function(delta) lateDelta = delta end)
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(log, ' ')"), "before timer after");

    // A function whose connection disconnects or whose owner ends runs no more, and an owner that the collector frees ends at the end of the frame.
    fixture.runLua("early:disconnect() owner = nil collectgarbage() collectgarbage()");
    fixture.frames(1);
    fixture.runLua("log = {}");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(log, ' ')"), "timer");

    // The function of the stage `haylen.stage.fixedUpdate` receives the fixed step, and the function of any other stage the seconds of the frame.
    EXPECT_EQ(fixture.lua("return tostring(fixedStep == 1 / 60) .. ' ' .. tostring(lateDelta == 1 / 60)"), "true true");
}

TEST_F(StagesLuaTest, RefusesAStageThatTheFrameDoesNotHaveAndAnOrderThatContradictsItself) {
    EXPECT_NE(fixture.lua("stages.add('haylen.stage.missing', function() end)").find("hooks the stage \"haylen.stage.missing\", which the frame does not have"), std::string::npos);
    EXPECT_NE(fixture.lua("stages.add('haylen.stage.update', function() end, {before = {'haylen.timers'}, after = {'haylen.timers'}})").find("before and after one another"), std::string::npos);
    EXPECT_NE(fixture.lua("stages.add('haylen.stage.update', function() end, {when = 1})").find("Unknown option \"when\"."), std::string::npos);
}

} // namespace haylen::lua::core
