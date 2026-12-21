#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

TEST(PhysicsHelper3DLuaTest, PushesASleepingBodyOnlyWhenTheForceOrTorqueWakesIt) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        world:addBody({type = 'static', shape = physics3d.newBox({20, 1, 20}), position = {0, -0.5, 0}})
        ball = world:addBody({shape = physics3d.newSphere(0.25), position = {0, 0.25, 0}})
        for step = 1, 120 do world:step(1 / 60) end
        asleep = ball.awake
        ball:applyForce({50, 0, 0}, nil, {wake = false})
        ball:applyTorque({0, 50, 0}, {wake = false})
        world:step(1 / 60)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return tostring(asleep) .. ' ' .. tostring(ball.awake) .. ' ' .. ball.linearVelocity.x"), "false false 0.0");
    EXPECT_EQ(fixture.lua("ball:applyForce({1, 0, 0}) return tostring(ball.awake)"), "true");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(ball.applyTorque, ball, {0, 1, 0}, {wake = false, gently = true}) return message:match('Unknown.*')"), "Unknown option \"gently\".");
}

TEST(PhysicsHelper3DLuaTest, RunsStepHooksBeforeAndAfterEachStepUntilRemovedOrTheirOwnerEnds) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place, {gravity = {0, 0, 0}})
        ball = world:addBody({shape = physics3d.newSphere(0.5), linearDamping = 0})
        order = {}
        owner = {}
        before = world:addStepHook('before', function(seconds)
            order[#order + 1] = 'before ' .. string.format('%.3f', seconds)
            ball:applyForce({ball.mass, 0, 0})
        end)
        after = world:addStepHook('after', function() order[#order + 1] = 'after ' .. string.format('%.3f', ball.linearVelocity.x) end, {owner = owner})
        world:step(0.5)
        world:removeStepHook(before)
        world:removeStepHook(before)
        world:step(0.5)
        owner = nil
        collectgarbage()
        collectgarbage()
    )");
    // clang-format on

    fixture.frames(1);
    EXPECT_EQ(fixture.lua("world:step(0.5) return table.concat(order, ', ')"), "before 0.500, after 0.500, after 0.500");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addStepHook, world, 'during', function() end) return message:match('unknown value.*')"), "unknown value 'during')");
}

TEST(PhysicsHelper3DLuaTest, PullsWithForceFieldsPushesWithExplosionsAndDragsWithGrabbers) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        m = require('haylen.math')
        place = nodes.newWorld()
        world = physics3d.world(place, {gravity = {0, 0, 0}})
        ball = world:addBody({shape = physics3d.newSphere(0.25), position = {4, 0, 0}, linearDamping = 0})
        crate = world:addBody({shape = physics3d.newBox({1, 1, 1}), position = {0, 0, -20}, linearDamping = 0})
        planet = world:addForceField({kind = 'radial', radius = 10, strength = 5})
        for step = 1, 30 do world:step(1 / 60) end
        pulled = ball.linearVelocity.x
        hits = world:explode({center = {0, 0, -22}, radius = 5, impulse = 50, falloff = 'none'})
        hand = world:addGrabber({hertz = 4})
        took = hand:grab(m.ray3d({0, 10, -20}, {0, -1, 0}))
        hand:moveTo({0, 3, -20})
        for step = 1, 120 do world:step(1 / 60) end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return string.format('%.1f %d %s %d %s', pulled, #hits, tostring(hits[1].body == crate), planet.bodyCount, planet.kind)"), "-2.5 1 true 1 radial");
    EXPECT_EQ(fixture.lua("return string.format('%s %s %.1f %.1f', tostring(took), tostring(hand.body == crate), hand.handle.y, hand.target.y)"), "true true 3.0 3.0");
    EXPECT_EQ(fixture.lua("hand:release() planet.strength = 2 return tostring(hand.holding) .. ' ' .. planet.strength .. ' ' .. tostring(planet.valid)"), "false 2.0 true");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addForceField, world, {kind = 'buoyancy', radius = 2}) return message:match('A 3D.*')"), "A 3D force field of water needs a box, whose top face is its surface. Give it a \"size\" instead of a \"radius\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addForceField, world, {radius = 1, pull = 2}) return message:match('Unknown.*')"), "Unknown option \"pull\".");
}

// A step hook floats a crate of half the density of water without waking it, so the crate settles with half of it under the surface and falls asleep, and water that wakes it floats it again.
TEST(PhysicsHelper3DLuaTest, FloatsABodyFromAStepHook) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        crate = world:addBody({shape = physics3d.newBox({1, 1, 1}), position = {0, 2, 0}})
        water = {surface = {0, 0, 0}, buoyancy = 2, linearDrag = 0.5}
        floated = 0
        world:addStepHook('before', function(seconds)
            if crate:applyBuoyancy(water, seconds, {wake = false}) then floated = floated + 1 end
        end)
        for step = 1, 1200 do world:step(1 / 60) end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return string.format('%s %s %.1f', tostring(floated > 100), tostring(crate.awake), math.abs(crate.y))"), "true false 0.0");
    EXPECT_EQ(fixture.lua("return tostring(crate:applyBuoyancy(water, 1 / 60, {wake = false})) .. ' ' .. tostring(crate:applyBuoyancy(water, 1 / 60)) .. ' ' .. tostring(crate.awake)"), "false true true");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(crate.applyBuoyancy, crate, {surface = {0, 0, 0}, normal = {0, 0, 0}}, 1 / 60) return message:match('The normal.*')"), "The normal of the surface of water must be a vector of finite numbers that is not zero.");
}

} // namespace haylen::lua::physics3d
