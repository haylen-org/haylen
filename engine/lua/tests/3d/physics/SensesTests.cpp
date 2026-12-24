#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

// Gives bodies of 3D worlds sights and hearings from Lua and checks the events of their perceptions after each step, with the bodies they perceived.
class PhysicsSenses3DTest : public ::testing::Test {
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

TEST_F(PhysicsSenses3DTest, SeesAndLosesTheBodiesInItsConeAfterEachStep) {
    // clang-format off
    fixture.runLua(R"(
        sight = guard:addSight({angle = math.pi / 2, range = 15, mask = 2})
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

TEST_F(PhysicsSenses3DTest, HearsNoisesIntoAPerceptionThatSensesShare) {
    // clang-format off
    fixture.runLua(R"(
        memory = ai.newPerception({forgetAfter = 2})
        sight = guard:addSight({perception = memory, mask = 2, enabled = false})
        hearing = guard:addHearing({perception = memory, range = 20, occlusion = 0.5})
        heard = {}
        memory:on('perceived', function(record) heard[#heard + 1] = record.sense .. ' ' .. string.format('%.2f', record.strength) .. ' ' .. tostring(record.target == player) end)
        world:reportNoise({0, 0, -10}, {range = 20, source = player})
        world:reportNoise({0, 0, 5}, {range = 10, loudness = 0.5})
        world:step(1 / 60)
    )");
    // clang-format on

    EXPECT_EQ(lua("return table.concat(heard, ', ')"), "hearing 0.50 true, hearing 0.25 false");
    EXPECT_EQ(lua("return tostring(sight.perception == hearing.perception) .. ' ' .. hearing.range .. ' ' .. hearing.occlusion .. ' ' .. tostring(memory:records()[2].target)"), "true 20.0 0.5 nil");
    EXPECT_NE(lua("guard:addSight({angle = 7})").find("The angle of a 3D sight must be a number of radians above 0 and at most two pi."), std::string::npos);
    EXPECT_NE(lua("guard:addHearing({radius = 3})").find("Unknown option \"radius\"."), std::string::npos);
    EXPECT_NE(lua("world:reportNoise({0, 0, 0}, {loudness = 2})").find("The loudness of a noise must be a number from 0 to 1."), std::string::npos);

    // The number that the app gives a target stays that number, beside a body whose id is the same, and a body goes in as a body.
    fixture.runLua("for number = 1, 3 do memory:report({target = number, sense = 'hearing'}) end guard:addHearing({perception = memory}) memory:report({target = player}) world:step(1 / 60)");
    EXPECT_EQ(lua("return memory:find(1).target .. ' ' .. memory:find(2).target .. ' ' .. memory:find(3).target .. ' ' .. memory:find(3).sense .. ' ' .. tostring(memory:find(player).target == player) .. ' ' .. memory:find(player).sense"), "1 2 3 hearing true touch");
    EXPECT_EQ(lua("return tostring(memory:forget(player)) .. ' ' .. tostring(memory:find(player)) .. ' ' .. memory:find(2).target"), "true nil 2");

    // A perception serves the senses of one world.
    EXPECT_NE(lua("local otherPlace = nodes.newWorld() local other = physics3d.world(otherPlace) local body = other:addBody({type = 'static', shape = physics3d.newBox({1, 1, 1})}) body:addSight({perception = memory})").find("A perception serves the senses of one physics world."), std::string::npos);
    EXPECT_EQ(lua("sight:destroy() return tostring(sight.valid)"), "false");
    EXPECT_NE(lua("return sight.range").find("The 3D sense was destroyed."), std::string::npos);
}

TEST_F(PhysicsSenses3DTest, KeepsSensesActingWhileTheAppHoldsNone) {
    // clang-format off
    fixture.runLua(R"(
        seen, heard = 0, 0
        guard:addSight({range = 15, mask = 2}).perception:on('perceived', function() seen = seen + 1 end)
        guard:addHearing({range = 20}).perception:on('perceived', function() heard = heard + 1 end)
        collectgarbage()
        collectgarbage()
        world:reportNoise({0, 0, -5}, {range = 10})
        world:step(1 / 60)
        world:step(1 / 60)
    )");
    // clang-format on

    EXPECT_EQ(lua("return seen .. ' ' .. heard"), "1 1");
}

TEST_F(PhysicsSenses3DTest, EndsWhatDependsOnABodyWithTheBody) {
    // clang-format off
    fixture.runLua(R"(
        kept = setmetatable({}, {__mode = 'v'})
        kept.sight = guard:addSight({range = 15, mask = 2})
        kept.hearing = guard:addHearing()
        kept.raycast = world:addRaycast({body = guard, direction = {0, 0, -1}, length = 20})
        lost = 0
        kept.sight.perception:on('lost', function(record) lost = lost + (record.target == player and 1 or 0) end)
        world:step(1 / 60)
        guard:destroy()
        ended = not kept.sight.valid and not kept.hearing.valid and not kept.raycast.valid
        collectgarbage()
        collectgarbage()
        world:step(1 / 60)
        world:step(1 / 60)
    )");
    // clang-format on

    EXPECT_EQ(lua("return tostring(ended) .. ' ' .. lost .. ' ' .. tostring(next(kept) == nil)"), "true 1 true");
}

} // namespace haylen::lua::physics3d
