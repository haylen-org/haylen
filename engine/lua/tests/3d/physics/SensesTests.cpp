#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

// Gives bodies of 3D worlds sights and hearings from Lua and checks the events of their perceptions after each step, with the bodies they perceived.
class PhysicsSenses3DLuaTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            physics3d = require('haylen.physics3d')
            nodes = require('haylen.nodes')
            ai = require('haylen.ai')
            place = nodes.newWorld()
            world = physics3d.world(place, {gravity = {0, 0, 0}})
            guard = world:addBody({type = 'kinematic', shape = physics3d.newBox({1, 1, 1})})
            player = world:addBody({type = 'kinematic', shape = physics3d.newBox({1, 2, 1}), position = {0, 0, -10}, category = 2})
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(PhysicsSenses3DLuaTest, SeesAndLosesTheBodiesInItsConeAfterEachStep) {
    // clang-format off
    fixture.runLua(R"(
        sight = physics3d.newSight(guard, {angle = math.pi / 2, range = 15, mask = 2})
        log = {}
        sight.perception:on('perceived', function(record) log[#log + 1] = 'perceived ' .. tostring(record.target == player) .. ' ' .. record.team end)
        sight.perception:on('lost', function(record) log[#log + 1] = 'lost ' .. tostring(record.position.z) end)
        world:step(1 / 60)
        seen = #sight.visible
        player.position = {0, 0, 10}
        world:step(1 / 60)
    )");
    // clang-format on

    EXPECT_EQ(lua("return seen .. ' ' .. #sight.visible .. ' ' .. table.concat(log, ', ')"), "1 0 perceived true 2, lost -10.0");
    EXPECT_EQ(lua("local record = sight.perception:find(player) return record.sense .. ' ' .. tostring(record.sensed) .. ' ' .. tostring(record.target == player)"), "sight false true");
    EXPECT_EQ(lua("return string.format('%.2f', sight.angle) .. ' ' .. sight.range .. ' ' .. sight.loseRange .. ' ' .. sight.mask .. ' ' .. tostring(sight.forward) .. ' ' .. tostring(sight.enabled)"), "1.57 15.0 15.0 2 Vec3(0.0, 0.0, -1.0) true");
    EXPECT_EQ(lua("return #sight:debugLines(8) .. ' ' .. tostring(sight.valid)"), "72 true");
}

TEST_F(PhysicsSenses3DLuaTest, HearsNoisesIntoAPerceptionThatSensesShare) {
    // clang-format off
    fixture.runLua(R"(
        memory = ai.newPerception({forgetAfter = 2})
        sight = physics3d.newSight(guard, {perception = memory, mask = 2, enabled = false})
        hearing = physics3d.newHearing(guard, {perception = memory, range = 20, occlusion = 0.5})
        heard = {}
        memory:on('perceived', function(record) heard[#heard + 1] = record.sense .. ' ' .. string.format('%.2f', record.strength) .. ' ' .. tostring(record.target == player) end)
        world:reportNoise({0, 0, -10}, {range = 20, source = player})
        world:reportNoise({0, 0, 5}, {range = 10, loudness = 0.5})
        world:step(1 / 60)
    )");
    // clang-format on

    EXPECT_EQ(lua("return table.concat(heard, ', ')"), "hearing 0.50 true, hearing 0.25 false");
    EXPECT_EQ(lua("return tostring(sight.perception == hearing.perception) .. ' ' .. hearing.range .. ' ' .. hearing.occlusion .. ' ' .. tostring(memory:records()[2].target)"), "true 20.0 0.5 nil");
    EXPECT_NE(lua("physics3d.newSight(guard, {angle = 7})").find("The angle of a 3D sight must be a number of radians above 0 and at most two pi."), std::string::npos);
    EXPECT_NE(lua("physics3d.newHearing(guard, {radius = 3})").find("Unknown option \"radius\"."), std::string::npos);
    EXPECT_NE(lua("world:reportNoise({0, 0, 0}, {loudness = 2})").find("The loudness of a noise must be a number from 0 to 1."), std::string::npos);

    // A perception serves the senses of one world.
    EXPECT_NE(lua("local otherPlace = nodes.newWorld() local other = physics3d.world(otherPlace) local body = other:addBody({type = 'static', shape = physics3d.newBox({1, 1, 1})}) physics3d.newSight(body, {perception = memory})").find("A perception serves the senses of one physics world."), std::string::npos);
    EXPECT_EQ(lua("sight:destroy() return tostring(sight.valid)"), "false");
    EXPECT_NE(lua("return sight.range").find("The 3D sense was destroyed."), std::string::npos);
}

} // namespace haylen::lua::physics3d
