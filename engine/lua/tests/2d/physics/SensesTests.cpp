#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::physics2d {

// Gives bodies of 2D worlds sights and hearings from Lua and checks the events of their perceptions after each step, with the bodies they perceived and positions of two dimensions.
class PhysicsSenses2DTest : public ::testing::Test {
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

TEST_F(PhysicsSenses2DTest, SeesHearsAndForgetsWithTheStepsOfTheWorld) {
    // clang-format off
    fixture.runLua(R"(
        memory = ai.newPerception({forgetAfter = 0.5})
        sight = guard:addSight({perception = memory, angle = math.pi / 2, range = 300, mask = 2})
        hearing = guard:addHearing({perception = memory, range = 500})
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
    EXPECT_NE(lua("guard:addSight({angle = 0})").find("The angle of a 2D sight must be a number of radians above 0 and at most two pi."), std::string::npos);
    EXPECT_NE(lua("guard:addSight({fov = 1})").find("Unknown option \"fov\"."), std::string::npos);
    EXPECT_NE(lua("world:reportNoise({0, 0}, {range = -1})").find("The range of a noise must be a finite number of world units above zero."), std::string::npos);
    EXPECT_EQ(lua("hearing:destroy() return tostring(hearing.valid)"), "false");
}

TEST_F(PhysicsSenses2DTest, KeepsSensesAndHelpersActingWhileTheAppHoldsNone) {
    // clang-format off
    fixture.runLua(R"(
        seen, heard = 0, 0
        guard:addSight({range = 300, mask = 2}).perception:on('perceived', function() seen = seen + 1 end)
        guard:addHearing({range = 500}).perception:on('perceived', function() heard = heard + 1 end)
        crate = world:addBody({shape = physics2d.newBox({20, 20}), position = {0, 500}})
        world:addForceField({kind = 'directional', position = {0, 500}, radius = 200, direction = {1, 0}, strength = 400, acceleration = true})
        car = world:addVehicle({position = {0, -500}}).body
        collectgarbage()
        collectgarbage()
        world:reportNoise({100, 0}, {range = 400})
        for step = 1, 30 do world:step(1 / 60) end
    )");
    // clang-format on

    EXPECT_EQ(lua("return seen .. ' ' .. heard .. ' ' .. tostring(crate.x > 1) .. ' ' .. tostring(car.valid)"), "1 1 true true");
}

TEST_F(PhysicsSenses2DTest, EndsWhatDependsOnABodyWithTheBody) {
    // clang-format off
    fixture.runLua(R"(
        kept = setmetatable({}, {__mode = 'v'})
        kept.sight = guard:addSight({range = 300, mask = 2})
        kept.hearing = guard:addHearing()
        kept.vehicle = world:addTopDownVehicle({position = {0, 500}})
        lost = 0
        kept.sight.perception:on('lost', function(record) lost = lost + (record.target == player and 1 or 0) end)
        world:step(1 / 60)
        guard:destroy()
        kept.vehicle.body:destroy()
        ended = not kept.sight.valid and not kept.hearing.valid and not kept.vehicle.valid
        collectgarbage()
        collectgarbage()
        world:step(1 / 60)
        world:step(1 / 60)
    )");
    // clang-format on

    EXPECT_EQ(lua("return tostring(ended) .. ' ' .. lost .. ' ' .. tostring(next(kept) == nil)"), "true 1 true");
}

} // namespace haylen::lua::physics2d
