#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::physics2d {

// Gives bodies of 2D worlds sights and hearings from Lua and checks the events of their perceptions after each step, with the bodies they perceived and positions of two dimensions.
class PhysicsSenses2DLuaTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            physics2d = require('haylen.physics2d')
            ai = require('haylen.ai')
            nodesWorld = require('haylen.nodes').newWorld()
            world = physics2d.world(nodesWorld, {gravity = {0, 0}})
            guard = world:addBody({type = 'kinematic', shape = physics2d.newBox({20, 20})})
            player = world:addBody({type = 'kinematic', position = {200, 0}, shape = physics2d.newBox({20, 40}), category = 2})
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(PhysicsSenses2DLuaTest, SeesHearsAndForgetsWithTheStepsOfTheWorld) {
    // clang-format off
    fixture.runLua(R"(
        memory = ai.newPerception({forgetAfter = 0.5})
        sight = physics2d.newSight(guard, {perception = memory, angle = math.pi / 2, range = 300, mask = 2})
        hearing = physics2d.newHearing(guard, {perception = memory, range = 500})
        log = {}
        memory:on('perceived', function(record) log[#log + 1] = record.sense .. ' ' .. tostring(record.target == player) .. ' ' .. tostring(record.position) end)
        memory:on('lost', function(record) log[#log + 1] = 'lost' end)
        memory:on('forgotten', function(record) log[#log + 1] = 'forgotten' end)
        world:step(1 / 60)
        player:setTransform({-200, 0}, 0)
        world:reportNoise({-200, 0}, {range = 400, source = player})
        world:step(1 / 60)
        for step = 1, 40 do world:step(1 / 60) end
    )");
    // clang-format on

    EXPECT_EQ(lua("return table.concat(log, ', ')"), "sight true Vec2(200.0, 0.0), hearing true Vec2(-200.0, 0.0), lost, forgotten");
    EXPECT_EQ(lua("return #sight.visible .. ' ' .. sight.range .. ' ' .. sight.mask .. ' ' .. tostring(sight.forward) .. ' ' .. hearing.range .. ' ' .. tostring(hearing.valid)"), "0 300.0 2 Vec2(1.0, 0.0) 500.0 true");
    EXPECT_NE(lua("physics2d.newSight(guard, {angle = 0})").find("The angle of a 2D sight must be a number of radians above 0 and at most two pi."), std::string::npos);
    EXPECT_NE(lua("physics2d.newSight(guard, {fov = 1})").find("Unknown option \"fov\"."), std::string::npos);
    EXPECT_NE(lua("world:reportNoise({0, 0}, {range = -1})").find("The range of a noise must be a finite number of world units above zero."), std::string::npos);
    EXPECT_EQ(lua("hearing:destroy() return tostring(hearing.valid)"), "false");
}

} // namespace haylen::lua::physics2d
