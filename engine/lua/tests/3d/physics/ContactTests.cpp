#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

TEST(PhysicsContact3DTest, CallsTheListenersOfContactsAndHitsAfterTheStep) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place, {hitThreshold = 2, sleepEnabled = false})
        floor = world:addBody({type = 'static', shape = physics3d.newBox({100, 1, 100}), position = {0, -0.5, 0}})
        ball = world:addBody({shape = physics3d.newSphere(0.5), position = {0, 2, 0}, hitEvents = true, persistEvents = true})
        begins, persists, hits, ends = {}, 0, {}, 0
        world:on('contactBegin', function(first, second, contact)
            begins[#begins + 1] = {first = first, second = second, contact = contact}
        end)
        world:on('contactPersist', function() persists = persists + 1 end)
        world:on('hit', function(first, second, contact) hits[#hits + 1] = contact end)
        world:on('contactEnd', function(first, second, contact) ends = ends + 1 end)
        for step = 1, 90 do world:step(1 / 60) end
        ball.position = {0, 6, 0}
        world:step(1 / 60)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("local event = begins[1] local ballFirst = event.first == ball local other = ballFirst and event.second or event.first local up = ballFirst and -event.contact.normal.y or event.contact.normal.y return #begins .. ' ' .. tostring(other == floor) .. ' ' .. #event.contact.points .. string.format(' %.1f', up)"), "1 true 1 1.0");
    EXPECT_EQ(fixture.lua("local point = begins[1].contact.points[1] return tostring(point.normalImpulse > 0) .. ' ' .. tostring(begins[1].contact.tangentImpulse >= 0) .. ' ' .. tostring(point.separation <= 0.01) .. ' ' .. tostring(begins[1].contact.speed > 4) .. string.format(' %.1f', math.abs(begins[1].contact.point.y))"), "true true true true 0.0");
    EXPECT_EQ(fixture.lua("return #hits .. ' ' .. ends .. ' ' .. tostring(persists > 20)"), "1 1 true");
    EXPECT_EQ(fixture.lua("return tostring(ball.hitEvents) .. ' ' .. tostring(ball.contactEvents) .. ' ' .. tostring(ball.sleepEvents) .. ' ' .. world.hitThreshold"), "true true false 2.0");
}

TEST(PhysicsContact3DTest, CallsTheListenersOfSensorsAndOfBodiesThatSleepOrWake) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        zone = world:addBody({type = 'static', shape = physics3d.newBox({4, 2, 4}), position = {0, 5, 0}, sensor = true})
        floor = world:addBody({type = 'static', shape = physics3d.newBox({100, 1, 100}), position = {0, -0.5, 0}})
        ball = world:addBody({shape = physics3d.newSphere(0.5), position = {0, 8, 0}, sleepEvents = true})
        entered, left, slept = 0, 0, 0
        world:on('sensorBegin', function(sensor, visitor) if sensor == zone and visitor == ball then entered = entered + 1 end end)
        world:on('sensorEnd', function(sensor, visitor) left = left + 1 end)
        world:on('bodySleep', function(body) if body == ball then slept = slept + 1 end end)
        waking = world:on('bodyWake', function(body) woke = body == ball end)
        for step = 1, 240 do world:step(1 / 60) end
        woke = false
        ball.awake = true
        world:step(1 / 60)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return entered .. ' ' .. left .. ' ' .. slept .. ' ' .. tostring(woke)"), "1 1 1 true");
    EXPECT_EQ(fixture.lua("ball.sleepEvents = false waking:disconnect() return tostring(ball.sleepEvents) .. ' ' .. tostring(waking.connected)"), "false false");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() world:on('hit', 3) end) return message:match('function expected.*')"), "function expected, got number)");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() world:on('contact', function() end) end) return message:match('The 3D.*')"), "The 3D physics world has no event \"contact\". Its events are \"contactBegin\", \"contactPersist\", \"contactEnd\", \"hit\", \"sensorBegin\", \"sensorEnd\", \"bodyWake\", \"bodySleep\", \"jointBreak\" and \"destroyed\".");
}

// A listener ends with its owner, so the world calls none of the listeners of an owner that ended.
TEST(PhysicsContact3DTest, CallsNoListenerOfAnOwnerThatEnded) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        place = require('haylen.nodes').newWorld()
        world = physics3d.world(place)
        floor = world:addBody({type = 'static', shape = physics3d.newBox({100, 1, 100}), position = {0, -0.5, 0}})
        ball = world:addBody({shape = physics3d.newSphere(0.5), position = {0, 2, 0}})
        ended, kept, owner, keeper = 0, 0, {}, {}
        world:on('contactBegin', function() ended = ended + 1 end, {owner = owner})
        world:on('contactBegin', function() kept = kept + 1 end, {owner = keeper})
    )");
    // clang-format on
    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("for step = 1, 90 do world:step(1 / 60) end return ended .. ' ' .. kept"), "0 1");
}

// The contact rules of a world are data that scripts set and read back, so a ghost passes the floor by its category and a ball of another category bounces.
TEST(PhysicsContact3DTest, ContactRulesIgnorePairsAndChangeMaterials) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        place = require('haylen.nodes').newWorld()
        world = physics3d.world(place)
        floor = world:addBody({type = 'static', shape = physics3d.newBox({100, 1, 100}), position = {0, -0.5, 0}})
        ghost = world:addBody({shape = physics3d.newSphere(0.5), position = {-2, 2, 0}, category = 2})
        ball = world:addBody({shape = physics3d.newSphere(0.5), position = {2, 2, 0}, linearDamping = 0, category = 4})
        world.contactRules = {ignore = {{first = 1, second = 2}}, ignoreGroups = {{first = 3, second = 5}}, materials = {{first = 4, second = 1, restitution = 1, friction = 0.2}}}
        bounced = false
        for step = 1, 120 do
            world:step(1 / 60)
            bounced = bounced or ball.linearVelocity.y > 3
        end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return tostring(ghost.position.y < -2) .. ' ' .. tostring(bounced)"), "true true");
    EXPECT_EQ(fixture.lua("local rules = world.contactRules return #rules.materials .. ' ' .. rules.materials[1].second .. string.format(' %.1f %.1f', rules.materials[1].friction, rules.materials[1].restitution) .. ' ' .. rules.ignoreGroups[1].first"), "1 1 0.2 1.0 3");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() world.contactRules = {ignoreGroups = {{first = 3}}} end) return message:match('The ignored.*') .. ' ' .. #world.contactRules.ignoreGroups"), "The ignored groups 1 of the contact rules of a 3D physics world need a group other than 0 on each side. 1");
}

} // namespace haylen::lua::physics3d
