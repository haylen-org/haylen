#include <gtest/gtest.h>
#include <lua.hpp>

#include <cstddef>
#include <optional>
#include <string>

#include "haylen/2d/physics/Characters2DClient.hpp"
#include "haylen/2d/physics/Ragdolls2DClient.hpp"
#include "haylen/2d/physics/Vehicles2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "support/AllocationTracker.hpp"
#include "support/LuaFixture.hpp"
#include "support/TiledMaps.hpp"

namespace haylen::lua::physics2d {

TEST(Physics2DTest, TellsWhatACrateMeetsAsItFalls) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        world = physics2d.world(require('haylen.nodes').newWorld(), {gravity = {0, 980}, pixelsPerMeter = 64, subSteps = 4})
        ground = world:addBody({type = 'static', position = {0, 400}, shape = physics2d.newBox({1000, 20}), friction = 0.8})
        zone = world:addBody({type = 'static', position = {0, 200}, shape = physics2d.newBox({200, 40}), sensor = true})
        crate = world:addBody({position = {0, 0}, locks = {rotation = true}, linearDamping = 0.1, shape = physics2d.newBox({32, 32}), density = 2, restitution = 0})
        crate.data = {name = 'crate'}
        events = {}
        world:on('contactBegin', function(contact) events[#events + 1] = 'begin ' .. (contact.first.data or contact.second.data).name begun = contact end)
        world:on('contactEnd', function() events[#events + 1] = 'end' end)
        world:on('hit', function(contact) hitSpeed = contact.speed end)
        world:on('sensorBegin', function(event) events[#events + 1] = 'sensed ' .. event.visitor.data.name .. ' ' .. tostring(event.sensor.sensor) .. ' ' .. tostring(event.sensorShape) end)
        world:on('sensorEnd', function() events[#events + 1] = 'left' end)
        for i = 1, 120 do world:step(1 / 60) end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return table.concat(events, ',')"), "sensed crate true nil,left,begin crate");
    EXPECT_EQ(fixture.lua("return math.floor(crate.y + 0.5) .. ' ' .. tostring(hitSpeed > 0) .. ' ' .. world.bodyCount .. ' ' .. world.pixelsPerMeter"), "374 true 3 64.0");

    // A contact that begins tells how fast the crate landed, where, from which side and with what impulse, point by point, and the contacts of a body tell the same from the body while it rests.
    EXPECT_EQ(fixture.lua("return tostring(begun.speed > 100) .. ' ' .. #begun.points .. ' ' .. math.abs(begun.normal.y) .. ' ' .. tostring(begun.points[1].normalImpulse > 0) .. ' ' .. tostring(begun.points[1].separation < 1) .. ' ' .. tostring(begun.point == begun.points[1].point) .. ' ' .. tostring(begun.firstShape)"), "true 2 1.0 true true true nil");
    EXPECT_EQ(fixture.lua("local c = crate:contacts()[1] return #c.points .. ' ' .. tostring(c.first == crate) .. ' ' .. tostring(c.second == ground) .. ' ' .. c.normal.y .. ' ' .. tostring(c.speed < 20) .. ' ' .. type(c.points[2].tangentImpulse)"), "2 true true 1.0 true number");
}

// The body of a query and of an event is the very value that made it, so a table finds what a script keeps under a body, and a body that takes the place of one that went is another key.
TEST(Physics2DTest, FindsWhatATableKeepsUnderABody) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        world = physics2d.world(require('haylen.nodes').newWorld(), {gravity = {0, 980}})
        ground = world:addBody({type = 'static', position = {0, 100}, shape = physics2d.newBox({400, 20})})
        crate = world:addBody({position = {0, 60}, shape = physics2d.newBox({32, 32})})
        names = {[ground] = 'ground', [crate] = 'crate'}
        world:on('contactBegin', function(contact) met = {names[contact.first], names[contact.second]} table.sort(met) end)
        for i = 1, 60 do world:step(1 / 60) end
        hit = world:raycast(require('haylen.math').ray2d({-100, 74}, {1, 0}, 200))
        seen, again = {[crate] = true}, 0
        for i = 1, 50 do
            crate:remove()
            crate = world:addBody({position = {0, 60}, shape = physics2d.newBox({32, 32})})
            again = again + (seen[crate] and 1 or 0)
            seen[crate] = true
        end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return table.concat(met, ' ') .. ' ' .. tostring(names[hit.body]) .. ' ' .. again"), "crate ground crate 0");
}

TEST(Physics2DTest, MovesPushesAndDestroysABody) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        world = physics2d.world(require('haylen.nodes').newWorld())
        crate = world:addBody({position = {0, 0}, locks = {rotation = true}, shape = physics2d.newBox({32, 32})})
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return crate.type .. ' ' .. tostring(crate.valid) .. ' ' .. tostring(crate.world == world) .. ' ' .. tostring(crate.locks.rotation) .. ' ' .. tostring(crate.mass > 0)"), "dynamic true true true true");
    fixture.runLua("crate.x = 50 crate.y = 100 crate.rotation = 0 crate.linearVelocity = {10, 0} crate.angularVelocity = 0 crate.linearDamping = 0 crate.angularDamping = 0 crate.gravityScale = 0 crate.bullet = true crate.awake = true crate.enabled = true");
    EXPECT_EQ(fixture.lua("return crate.position.x .. ' ' .. crate.linearVelocity.x .. ' ' .. crate.gravityScale .. ' ' .. tostring(crate.bullet) .. ' ' .. tostring(crate.awake) .. ' ' .. tostring(crate.enabled)"), "50.0 10.0 0.0 true true true");
    fixture.runLua("crate:applyImpulse({0, -10}) crate:applyForce({1, 0}) crate:applyForce({1, 0}, {50, 100}) crate:applyImpulse({1, 0}, {50, 100}) crate:applyTorque(1) crate:applyAngularImpulse(1) crate:setTransform({0, 0}, 0.5) crate.type = 'kinematic'");
    EXPECT_EQ(fixture.lua("return crate.type .. ' ' .. string.format('%.1f', crate.rotation) .. ' ' .. crate.linearDamping .. ' ' .. crate.angularDamping"), "kinematic 0.5 0.0 0.0");
    EXPECT_EQ(fixture.lua("local slider = world:addBody({locks = {x = true}}) local first = slider.locks slider.locks = {y = true} local locks = slider.locks slider:remove() return tostring(first.x) .. ' ' .. tostring(locks.x) .. ' ' .. tostring(locks.y) .. ' ' .. tostring(locks.rotation)"), "true false true false");
    EXPECT_EQ(fixture.lua("local coin = world:addBody({continuousThreshold = 0.2}) coin.continuousThreshold = 0.25 local threshold = coin.continuousThreshold coin:remove() return tostring(threshold)"), "0.25");
    EXPECT_NE(fixture.lua("world:addBody({continuousThreshold = -1})").find("A physics body needs a finite continuous threshold of zero or more."), std::string::npos);
    EXPECT_NE(fixture.lua("crate.linearDamping = -1").find("A physics body needs a finite damping of zero or more."), std::string::npos);

    EXPECT_EQ(fixture.lua("crate:remove() crate:remove() return tostring(crate.valid) .. ' ' .. world.bodyCount"), "false 0");
    EXPECT_NE(fixture.lua("return crate.x").find("The body was removed."), std::string::npos);
}

TEST(Physics2DTest, FindsBodiesWithTheOptionsOfAQuery) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        m = require('haylen.math')
        world = physics2d.world(require('haylen.nodes').newWorld())
        ground = world:addBody({type = 'static', position = {0, 400}, shape = physics2d.newBox({1000, 20}), category = 2})
        zone = world:addBody({type = 'static', position = {0, 200}, shape = physics2d.newBox({200, 40}), sensor = true})
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("local hit = world:raycast(m.ray2dBetween({0, 300}, {0, 1000}), {mask = 2}) return hit.body == ground and hit.body.category == 2 and hit.shape == nil and hit.normal.y < 0 and hit.fraction > 0 and hit.point.x == 0 and hit.point.y > 0 and hit.normal.x == 0"), "true");
    EXPECT_EQ(fixture.lua("return #world:queryRect({-10, 390, 20, 20}) .. ' ' .. #world:queryCircle({center = {0, 200}, radius = 5}, {sensors = true}) .. ' ' .. #world:queryPoint({0, 400}, {mask = 2})"), "1 1 1");
    EXPECT_NE(fixture.lua("world:queryRect({0, 0, -10, 10})").find("The rectangle of a 2D physics query must have a width and a height of zero or more."), std::string::npos);
}

TEST(Physics2DTest, GivesABodyChildrenOfEveryKind) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        world = physics2d.world(require('haylen.nodes').newWorld())
        local loop = physics2d.newChain({{0, 0}, {10, 0}, {10, 10}, {0, 10}}, {loop = true})
        hinge = world:addBody({type = 'static', position = {500, 0}, shape = physics2d.newCompound({{shape = physics2d.newCircle(4)}, {shape = loop}})})
        bob = world:addBody({position = {600, 0}})
        bob:addChild(physics2d.newPolygon({{0, 0}, {16, 0}, {16, 16}, {0, 16}}), {density = 1})
        bob:addChild(physics2d.newCapsule({0, 0}, {0, 20}, 4))
        bob:addChild(physics2d.newSegment({0, 0}, {10, 0}))
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("bob.mask = 1 bob.category = 4 bob.group = -3 return bob.mask .. ' ' .. bob.category .. ' ' .. bob.group .. ' ' .. bob.shape.kind .. ' ' .. hinge.shape.kind .. ' ' .. tostring(bob.bounds.width > 0)"), "1 4 -3 compound compound true");
    EXPECT_EQ(fixture.lua("local index = bob:addChild(physics2d.newCircle(2), {group = 5}) return index .. ' ' .. bob.childCount .. ' ' .. bob.group .. ' ' .. hinge.group"), "4 4 -3 0");
    EXPECT_EQ(fixture.lua("bob:removeChild(2) return bob.childCount"), "3");
    EXPECT_NE(fixture.lua("bob:addChild(physics2d.newBox({10, 10}), {density = -1})").find("A physics material needs a finite density, friction, restitution and rolling resistance of zero or more."), std::string::npos);
    EXPECT_NE(fixture.lua("bob:addChild(physics2d.newSegment({0, 0}, {0.1, 0}))").find("A physics segment needs ends more than 0.005 meters apart."), std::string::npos);
    EXPECT_EQ(fixture.lua("return bob.childCount"), "3");
}

TEST(Physics2DTest, JoinsBodiesWithAHingeAndATarget) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        world = physics2d.world(require('haylen.nodes').newWorld())
        hinge = world:addBody({type = 'static', position = {500, 0}, shape = physics2d.newCircle(4)})
        bob = world:addBody({position = {600, 0}, shape = physics2d.newBox({16, 16})})
        joint = world:addJoint('hinge', hinge, bob, {point = {500, 0}, motor = {state = 'velocity', targetVelocity = 1, maxTorque = 10}, lower = -1, upper = 1})
        grab = world:addJoint('target', bob, nil, {point = {600, 0}, spring = {frequency = 5, damping = 0.7}, motor = {maxForce = 100}})
        for i = 1, 10 do world:step(1 / 60) end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("joint.motor = {state = 'velocity', targetVelocity = 2, maxTorque = 10} grab.target = {610, 10} return tostring(joint.valid) .. ' ' .. joint.motor.targetVelocity .. ' ' .. joint.motor.state .. ' ' .. math.floor(grab.target.x + 0.5) .. ' ' .. tostring(grab.second) .. ' ' .. tostring(grab.first == bob)"), "true 2.0 velocity 610 nil true");
    EXPECT_NE(fixture.lua("return joint.target").find("Only target joints have a target."), std::string::npos);
    EXPECT_NE(fixture.lua("grab.motor = {state = 'velocity'}").find("Only hinges, sliders, wheels and distance joints drive at a velocity."), std::string::npos);
    EXPECT_NE(fixture.lua("world:addJoint('rope', hinge, bob)").find("unknown value 'rope'"), std::string::npos);
    EXPECT_NE(fixture.lua("world:addJoint('fixed', hinge, bob, {speed = 1})").find("Unknown option \"speed\""), std::string::npos);
    EXPECT_NE(fixture.lua("world:addJoint('distance', hinge, bob)").find("A distance joint needs a rest length of at least 0.005 meters."), std::string::npos);
    EXPECT_NE(fixture.lua("world:addJoint('hinge', hinge, bob, {lower = 1, upper = 0})").find("A hinge needs a lower limit"), std::string::npos);
    EXPECT_EQ(fixture.lua("joint:remove() return tostring(joint.valid)"), "false");
}

TEST(Physics2DTest, SetsTheGravityOfAWorldAndNamesItsEvents) {
    test::LuaFixture fixture;
    fixture.runLua("physics2d = require('haylen.physics2d') world = physics2d.world(require('haylen.nodes').newWorld())");

    EXPECT_EQ(fixture.lua("world.gravity = {0, 10} return world.gravity.y"), "10.0");
    EXPECT_NE(fixture.lua("physics2d.world(require('haylen.nodes').newWorld(), {pixelsPerMeter = 0})").find("positive pixels per meter"), std::string::npos);
    EXPECT_NE(fixture.lua("world:on('impact', function() end)").find("The 2D physics world has no event \"impact\". Its events are \"contactBegin\""), std::string::npos);
}

TEST(Physics2DTest, DrawsAWorldForDebuggingInsideACanvas) {
    test::LuaFixture fixture;
    fixture.runLua("physics2d = require('haylen.physics2d') world = physics2d.world(require('haylen.nodes').newWorld()) world:addBody({shape = physics2d.newBox({32, 32})})");

    EXPECT_NE(fixture.lua("world:debugDraw()").find("No canvas is active."), std::string::npos);
    fixture.runLua("require('haylen.scene').push({render = function() require('haylen.graphics2d').beginWorld(require('haylen.graphics2d').newCamera()) world:debugDraw({layer = 5}) end})");
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(Physics2DTest, StopsTheStepWhenAListenerFailsAndKeepsTheListener) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        world = physics2d.world(require('haylen.nodes').newWorld(), {gravity = {0, 980}})
        world:addBody({type = 'static', position = {0, 400}, shape = physics2d.newBox({1000, 20})})
        world:addBody({position = {0, 384}, shape = physics2d.newBox({10, 10})})
        failing = world:on('contactBegin', function() error('contact failed') end)
    )");
    // clang-format on

    EXPECT_NE(fixture.lua("for i = 1, 60 do world:step(1 / 60) end").find("contact failed"), std::string::npos);
    EXPECT_EQ(fixture.lua("return tostring(failing.connected)"), "true");
}

// A world takes the selected backend or the one that it names, and a name that no backend has is refused with the names there are.
TEST(Physics2DTest, MakesWorldsWithTheBackendTheyName) {
    test::LuaFixture fixture;
    fixture.runLua("physics2d = require('haylen.physics2d') nodes = require('haylen.nodes') nodesWorld = nodes.newWorld() namedWorld = nodes.newWorld() world = physics2d.world(nodesWorld) named = physics2d.world(namedWorld, {backend = 'box2d'})");

    EXPECT_EQ(fixture.lua("return world.backend .. ' ' .. named.backend .. ' ' .. table.concat(physics2d.backends(), ',')"), "box2d box2d box2d");
    EXPECT_EQ(fixture.lua("return tostring(world.capabilities.joints and physics2d.capabilities().snapshots and physics2d.capabilities('box2d').shapeParts)"), "true");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics2d.world, nodes.newWorld(), {backend = 'acme'}) return message:match('No 2D.*')"), "No 2D physics backend is named \"acme\". The registered backends are \"box2d\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics2d.world, nodes.newWorld(), {backend = 1}) return tostring(message:find('string expected, got number', 1, true) ~= nil)"), "true");
}

TEST(Physics2DTest, StartsWorldsFromTheSectionOfHaylenJson) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Layers", "identifier": "com.haylen.app.layers", "physics2d": {"gravity": [0, 500], "categories": ["ground", "player", "ghost"]}})"}});
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        nodesWorld = require('haylen.nodes').newWorld()
        world = physics2d.world(nodesWorld)
        crate = physics2d.newBox({20, 20})
        world:addBody({type = 'static', shape = physics2d.newBox({400, 20}), position = {0, 100}, category = 'ground'})
        hero = world:addBody({shape = crate, position = {-60, 60}, category = 'player', mask = {'ground', 'player'}})
        ghost = world:addBody({shape = crate, position = {60, 60}, category = 'ghost', mask = 'player'})
        for i = 1, 90 do world:step(1 / 60) end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return string.format('%d %s %s %d %d %d', world.gravity.y, tostring(hero.y < 90), tostring(ghost.y > 120), hero.category, hero.mask, physics2d.category('ghost'))"), "500 true true 2 3 4");
    EXPECT_EQ(fixture.lua("return table.concat(physics2d.categories(), ',')"), "ground,player,ghost");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() hero.category = 'water' end) return message:match('No 2D.*')"), "No 2D collision category is named \"water\". The categories of \"physics2d.categories\" in \"haylen.json\" are \"ground\", \"player\", \"ghost\".");
}

// The events of a step that one call reads into a list match what the listeners hear, and a read whose events fit the tables that the list kept allocates nothing.
TEST(Physics2DTest, ReadsTheEventsOfAStepInOneCall) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        nodesWorld = require('haylen.nodes').newWorld()
        world = physics2d.world(nodesWorld, {gravity = {0, 980}})
        ground = world:addBody({type = 'static', position = {0, 400}, shape = physics2d.newBox({1000, 20})})
        ground.data = 'ground'
        zone = world:addBody({type = 'static', position = {0, 200}, shape = physics2d.newBox({200, 40}), sensor = true})
        zone.data = 'zone'
        crate = world:addBody({position = {0, 0}, shape = physics2d.newBox({32, 32})})
        crate.data = 'crate'
        heard, read, entered, left, contacts, hits, sensed = {}, {}, {}, {}, {}, {}, {}
        world:on('contactBegin', function(contact) heard[#heard + 1] = contact.first.data .. ' ' .. contact.second.data end)
        repeat
            world:step(1 / 60)
            for index = 1, world:readContactBegins(contacts) do
                read[#read + 1] = contacts[index].firstData .. ' ' .. contacts[index].secondData
            end
            for index = 1, world:readSensorBegins(sensed) do
                entered[#entered + 1] = sensed[index].sensorData .. ' ' .. sensed[index].visitorData
            end
            for index = 1, world:readSensorEnds(sensed) do
                left[#left + 1] = sensed[index].sensorData .. ' ' .. sensed[index].visitorData
            end
        until world:readHits(hits) > 0
        function readHitsAgain() return world:readHits(hits) end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return tostring(table.concat(read, ',') == table.concat(heard, ',')) .. ' ' .. #read"), "true 1");
    EXPECT_EQ(fixture.lua("return table.concat(entered, ',')"), "zone crate");
    EXPECT_EQ(fixture.lua("return table.concat(left, ',')"), "zone crate");
    EXPECT_EQ(fixture.lua("local a, b = hits[1].firstData, hits[1].secondData return tostring(a .. b == 'groundcrate' or a .. b == 'crateground') .. ' ' .. tostring(hits[1].speed > 0) .. ' ' .. tostring(hits[1].normalY ~= 0)"), "true true true");

    lua_State* L = fixture.lua();
    lua_getglobal(L, "readHitsAgain");
    std::size_t allocated = 0;
    {
        const test::AllocationTracker allocations;
        ASSERT_EQ(lua_pcall(L, 0, 1, 0), LUA_OK);
        allocated = allocations.getTotal();
    }

    EXPECT_EQ(allocated, 0U);
    EXPECT_GT(lua_tointeger(L, -1), 0);
    lua_pop(L, 1);
    EXPECT_NE(fixture.lua("world:readHits(5)").find("table expected"), std::string::npos);

    // The crate that leaves the ground ends its contact, and the lists then hold the events of that step.
    EXPECT_EQ(fixture.lua("crate.position = {0, -300} world:step(1 / 60) local count = world:readContactEnds(contacts) local a, b = contacts[1].firstData, contacts[1].secondData return count .. ' ' .. tostring(a .. b == 'groundcrate' or a .. b == 'crateground')"), "1 true");
}

TEST(Physics2DTest, PushesASleepingBodyOnlyWhenTheForceOrTorqueWakesIt) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        nodesWorld = require('haylen.nodes').newWorld()
        world = physics2d.world(nodesWorld, {gravity = {0, 980}})
        ground = world:addBody({type = 'static', position = {0, 400}, shape = physics2d.newBox({1000, 20})})
        crate = world:addBody({position = {0, 374}, shape = physics2d.newBox({32, 32})})
        for step = 1, 180 do world:step(1 / 60) end
        asleep = crate.awake
        crate:applyForce({crate.mass * 5000, 0}, nil, {wake = false})
        crate:applyTorque(crate.inertia * 50, {wake = false})
        world:step(1 / 60)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return tostring(asleep) .. ' ' .. tostring(crate.awake) .. ' ' .. crate.linearVelocity.x"), "false false 0.0");
    EXPECT_EQ(fixture.lua("crate:applyForce({1, 0}) return tostring(crate.awake)"), "true");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(crate.applyTorque, crate, 1, {wake = false, gently = true}) return message:match('Unknown.*')"), "Unknown option \"gently\".");
}

TEST(Physics2DTest, DeliversEveryEventWhenACallbackStepsTheWorld) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        nodesWorld = require('haylen.nodes').newWorld()
        world = physics2d.world(nodesWorld, {gravity = {0, 0}})
        world:addBody({type = 'static', position = {0, 0}, shape = physics2d.newBox({100, 20})})
        world:addBody({position = {0, -12}, shape = physics2d.newBox({10, 10})})
        world:addBody({type = 'static', position = {0, -28}, shape = physics2d.newBox({40, 24}), sensor = true})
        events = {}
        world:on('contactBegin', function()
            events[#events + 1] = 'contact'
            if not nested then
                nested = true
                world:step(0)
            end
        end)
        world:on('sensorBegin', function() events[#events + 1] = 'sensor' end)
    )");
    // clang-format on

    // The listener steps the world again, which replaces its event lists, yet the events of the outer step still arrive.
    EXPECT_EQ(fixture.lua("world:step(1 / 60) return table.concat(events, ',')"), "contact,sensor");
}

TEST(Physics2DTest, TellsScriptsOfContactsThatContinueAndOfBodiesThatWakeAndSleep) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        nodesWorld = require('haylen.nodes').newWorld()
        world = physics2d.world(nodesWorld)
        world:addBody({type = 'static', position = {0, 40}, shape = physics2d.newBox({200, 20})})
        crate = world:addBody({position = {0, 0}, shape = physics2d.newBox({20, 20}), persistEvents = true, sleepEvents = true})
        crate.data = 'crate'
        told, continued, listed = {}, 0, {}
        world:on('bodyWake', function(body) told[#told + 1] = 'woke ' .. body.data end)
        world:on('contactPersist', function(contact)
            continued = continued + 1
            pressed = #contact.points == 2 and (contact.first == crate or contact.second == crate)
        end)
        world:on('bodySleep', function(body) told[#told + 1] = 'slept ' .. body.data end)
        for _ = 1, 300 do
            world:step(1 / 60)
            read = (read or 0) + world:readContactPersists(listed)
        end
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return table.concat(told, ',') .. ' ' .. tostring(pressed) .. ' ' .. tostring(continued > 10) .. ' ' .. tostring(read == continued)"), "woke crate,slept crate true true true");
    EXPECT_EQ(fixture.lua("crate.sleepEvents = false crate.awake = true world:step(1 / 60) return tostring(crate.persistEvents) .. ' ' .. #told"), "true 2");
}

// A hook that destroys the world ends the step, so no later hook and no listener runs for the destroyed world.
TEST(Physics2DTest, RunsStepHooksBeforeAndAfterEachStepUntilRemovedOrTheirOwnerEnds) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        nodesWorld = require('haylen.nodes').newWorld()
        world = physics2d.world(nodesWorld, {gravity = {0, 0}})
        ball = world:addBody({position = {0, 0}, linearDamping = 0, shape = physics2d.newCircle(8)})
        order = {}
        owner = {}
        before = world:addStepHook('before', function(seconds)
            order[#order + 1] = 'before ' .. string.format('%.3f', seconds)
            ball:applyForce({ball.mass * 60, 0})
        end)
        after = world:addStepHook('after', function() order[#order + 1] = 'after ' .. tostring(ball.linearVelocity.x > 0) end, {owner = owner})
        world:step(0.5)
        before:disconnect()
        before:disconnect()
        world:step(0.5)
        owner = nil
        collectgarbage()
        collectgarbage()
    )");
    // clang-format on

    fixture.frames(1);
    EXPECT_EQ(fixture.lua("world:step(0.5) return table.concat(order, ', ')"), "before 0.500, after true, after true");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addStepHook, world, 'during', function() end) return message:match('unknown value.*')"), "unknown value 'during')");
    EXPECT_EQ(fixture.lua("world:addStepHook('before', function() world:destroy() end) world:addStepHook('after', function() order[#order + 1] = 'late' end) world:step(0.5) return tostring(world.destroyed) .. ' ' .. #order"), "true 3");
}

// A world that `destroy` ended lets its listeners and the data of its bodies go, and its world, bodies and joints fail with sentences that name what was destroyed, while a shape that its bodies shared lives on and the world that held it gives a new physics world in its place.
TEST(Physics2DTest, DestroysWorldsFromLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        nodesWorld = require('haylen.nodes').newWorld()
        world = physics2d.world(nodesWorld, {gravity = {0, 0}})
        box = physics2d.newBox({10, 10})
        crate = world:addBody({position = {0, 0}, shape = box})
        hinge = world:addJoint('fixed', crate, world:addBody({position = {20, 0}}))
        crate.data = {name = 'Crate'}
        world:on('contactBegin', function() end)
        world:destroy()
        world:destroy()
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return tostring(world.destroyed) .. ' ' .. tostring(crate.valid) .. ' ' .. box.kind .. ' ' .. tostring(hinge.valid)"), "true false box false");
    EXPECT_NE(fixture.lua("world:step(1 / 60)").find("The physics world was destroyed."), std::string::npos);
    EXPECT_NE(fixture.lua("return world.bodyCount").find("The physics world was destroyed."), std::string::npos);
    EXPECT_NE(fixture.lua("world:on('contactBegin', function() end)").find("The physics world was destroyed."), std::string::npos);
    EXPECT_NE(fixture.lua("world:raycast(require('haylen.math').ray2d({0, 0}, {1, 0}, 10))").find("The physics world was destroyed."), std::string::npos);
    EXPECT_NE(fixture.lua("world:addVehicle({position = {0, 0}})").find("The physics world was destroyed."), std::string::npos);
    EXPECT_NE(fixture.lua("return crate.x").find("The physics world of the body was destroyed."), std::string::npos);
    EXPECT_NE(fixture.lua("return hinge.type").find("The physics world of the joint was destroyed."), std::string::npos);
    EXPECT_EQ(fixture.lua("crate:remove() return tostring(physics2d.world(nodesWorld).destroyed)"), "false");
}

// A body gives one occluder of the lights of 2D for each part of its shape, placed where the body stands.
TEST(Physics2DTest, BuildsTheOccludersOfABody) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        nodesWorld = require('haylen.nodes').newWorld()
        world = physics2d.world(nodesWorld, {gravity = {0, 0}})
        crate = world:addBody({position = {100, 50}, shape = physics2d.newBox({20, 20})})
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("local list = crate:occluders() return #list .. ' ' .. #list[1].points .. ' ' .. list[1].x .. ' ' .. tostring(list[1].closed)"), "1 4 100.0 true");
    EXPECT_NE(fixture.lua("crate:remove() crate:occluders()").find("The body was removed."), std::string::npos);
}

TEST(Physics2DTest, FollowsTheCollisionOfATiledMap) {
    test::LuaFixture fixture(test::TiledMaps::packageFiles());
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        tiled = require('haylen.tiled')
        nodesWorld = require('haylen.nodes').newWorld()
        world = physics2d.world(nodesWorld, {gravity = {0, 0}})
        map = tiled.newMap(require('haylen.assets').load('maps/island.tmj'))
        collision = world:addTileCollision(map)
        owner = {}
        owned = world:addTileCollision(tiled.newMap(require('haylen.assets').load('maps/island.tmj')), {owner = owner})
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("local bodies = collision:bodies() return #bodies .. ' ' .. bodies[1].type .. ' ' .. tostring(bodies[1].world == world) .. ' ' .. tostring(collision.valid) .. ' ' .. world.bodyCount"), "5 static true true 10");

    // Digging a solid tile out of the ground takes its loop away once the world steps.
    EXPECT_EQ(fixture.lua("local ground = collision:bodies()[1] map:setTile('ground', 3, 0, 1) local before = #ground:outlines() world:step(1 / 60) return before .. ' ' .. #ground:outlines()"), "4 3");

    // The collision ends with its owner or with `remove`, which removes its bodies.
    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(owned.valid) .. ' ' .. world.bodyCount"), "false 5");
    EXPECT_EQ(fixture.lua("local first = collision:bodies()[1] collision:remove() return tostring(collision.valid) .. ' ' .. world.bodyCount .. ' ' .. tostring(first.valid)"), "false 0 false");
    EXPECT_NE(fixture.lua("world:addTileCollision(require('haylen.assets').load('maps/island.tmj'))").find("haylen.Map2D expected, got haylen.MapAsset2D"), std::string::npos);
    EXPECT_NE(fixture.lua("world:addTileCollision(map, {owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
}

// Everything that a world keeps for the app ends with it, whether or not the app holds it, and leaves nothing for the collector to keep.
TEST(Physics2DTest, EndsEverySenseAndHelperWithTheEndOfItsWorld) {
    test::LuaFixture fixture(test::TiledMaps::packageFiles());
    // clang-format off
    fixture.runLua(R"(
        local physics2d = require('haylen.physics2d')
        nodesWorld = require('haylen.nodes').newWorld()
        world = physics2d.world(nodesWorld, {gravity = {0, 500}})
        local guard = world:addBody({type = 'kinematic', shape = physics2d.newBox({20, 20})})
        local standing = physics2d.newCapsule({0, -44}, {0, -12}, 12)
        holding = {
            sight = guard:addSight({range = 300}),
            hearing = guard:addHearing({range = 300}),
            vehicle = world:addVehicle({position = {0, -500}}),
            topDownVehicle = world:addTopDownVehicle({position = {500, -500}}),
            character = world:addCharacter({shape = standing, position = {1000, 0}}),
            rigidCharacter = world:addRigidCharacter({shape = standing, position = {1500, 0}}),
            grabber = world:addGrabber({pickRadius = 30}),
            forceField = world:addForceField({kind = 'directional', position = {0, 500}, radius = 200, direction = {1, 0}, strength = 400}),
            terrain = world:addTerrain({columns = 33, rows = 17, position = {2000, 0}}),
            fluid = world:addFluid({radius = 4, smoothingRadius = 16, maxParticles = 100}),
            tileCollision = world:addTileCollision(require('haylen.tiled').newMap(require('haylen.assets').load('maps/island.tmj'))),
            soundOcclusion = world:addSoundOcclusion(),
            rope = world:addRope({from = {3000, 0}, to = {3100, 0}, segments = 4}),
            ragdoll = world:addRagdoll({position = {4000, 0}}),
        }
        kept = setmetatable({}, {__mode = 'v'})
        for kind, each in pairs(holding) do kept[kind] = each end
        function valid()
            local kinds = {}
            for kind, each in pairs(holding) do kinds[#kinds + 1] = each.valid and kind or nil end
            table.sort(kinds)
            return table.concat(kinds, ' ')
        end
        world:step(1 / 60)
    )");
    // clang-format on
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    ASSERT_EQ(fixture.lua("return valid()"), "character fluid forceField grabber hearing ragdoll rigidCharacter rope sight soundOcclusion terrain tileCollision topDownVehicle vehicle");

    EXPECT_EQ(fixture.lua("world:destroy() return valid()"), "");
    EXPECT_EQ(fixture.lua("holding = nil collectgarbage() collectgarbage() return tostring(next(kept) == nil)"), "true");
}

TEST(Physics2DTest, JoinsTheSnapshotsAsAPartThatRollsBackItsSteps) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        nodes = require('haylen.nodes')
        snapshots = require('haylen.snapshots')
        place = nodes.newWorld()
        world = physics2d.world(place)
        world:addBody({type = 'static', shape = physics2d.newBox({1000, 20}), position = {0, 400}})
        crate = world:addBody({shape = physics2d.newBox({32, 32}), position = {0, 0}})
        snapshots.add('physics2d', world)
        for step = 0, 19 do snapshots.save(step) world:step(1 / 60) end
        first = snapshots.hash(15)
        ahead = world:stateHash()
        snapshots.restore(10)
        for step = 10, 19 do snapshots.save(step) world:step(1 / 60) end
        replayed = world:stateHash()
        snapshots.restore(10)
        crate:applyImpulse({crate.mass * 300, 0})
        for step = 10, 19 do world:step(1 / 60) end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return tostring(snapshots.hash(15) == first) .. ' ' .. tostring(replayed == ahead) .. ' ' .. tostring(world:stateHash() ~= ahead) .. ' ' .. tostring(crate.x > 10)"), "true true true true");
}

// The controls of a vehicle belong to the state of its world, so a rollback takes them back with the bodies.
TEST(Physics2DTest, RollsTheHelpersOfAWorldBackWithItsBodies) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        snapshots = require('haylen.snapshots')
        world = physics2d.world(require('haylen.nodes').newWorld())
        world:addBody({type = 'static', shape = physics2d.newBox({2000, 20}), position = {0, 400}})
        car = world:addVehicle({position = {0, 350}})
        snapshots.add('physics2d', world)
        function drive(from)
            for step = from, 39 do
                snapshots.save(step)
                if step == 10 then car.forward = 1 end
                world:step(1 / 60)
            end
        end
        drive(0)
        ahead = world:stateHash()
        snapshots.restore(10)
        restored = car.forward
        drive(10)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return tostring(restored == 0) .. ' ' .. tostring(car.forward == 1) .. ' ' .. tostring(world:stateHash() == ahead)"), "true true true");
}

// The car, the character and the ragdoll of a script are those that a plugin drives, and what a plugin adds reaches the script as the same object however often it is handed over.
TEST(Physics2DTest, SharesItsVehiclesCharactersAndRagdollsWithPlugins) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d')
        world = physics2d.world(require('haylen.nodes').newWorld(), {gravity = {0, 0}})
        car = world:addTopDownVehicle({position = {0, 0}})
        hero = world:addCharacter({shape = physics2d.newCircle(12), position = {500, 0}})
        doll = world:addRagdoll({position = {1000, 0}})
    )");
    // clang-format on

    lua_State* state = fixture.lua();
    // clang-format off
    const auto read = [state](const char* name) {
        lua_getglobal(state, name);
        const std::optional<HaylenInstance> given = RegisteredObjects::read(state, -1);
        lua_pop(state, 1);
        return given.value_or(HaylenInstance{});
    };
    const auto push = [state](const char* name, HaylenInstance object) {
        RegisteredObjects::push(state, object);
        lua_setglobal(state, name);
    };
    // clang-format on

    const auto vehicles = fixture.engine().getClient<haylen::physics2d::Vehicles2DClient>();
    const auto ragdolls = fixture.engine().getClient<haylen::physics2d::Ragdolls2DClient>();
    const auto characters = fixture.engine().getClient<haylen::physics2d::Characters2DClient>();
    const haylen::physics2d::Vehicles2DClient::VehicleOfWorld known = vehicles.fromInstance(read("car"));
    vehicles.setInput(known.world, known.vehicle, {.forward = 0.5F, .handBrake = true});
    static_cast<void>(characters.move(characters.fromInstance(read("hero")), {30.0F, 0.0F}));
    EXPECT_EQ(fixture.lua("return string.format('%s %s %.0f', car.forward, tostring(car.handBrake), hero.position.x)"), "0.5 true 530");
    const haylen::physics2d::Ragdolls2DClient::RagdollOfWorld figure = ragdolls.fromInstance(read("doll"));
    push("same", ragdolls.getInstance(figure.world, figure.ragdoll));
    EXPECT_EQ(fixture.lua("return string.format('%s %s %s', tostring(same == doll), tostring(doll:joint('head') ~= nil), tostring(doll:joint('chest')))"), "true true nil");

    const auto lifetimes = fixture.engine().getClient<haylen::core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({});
    haylen::physics2d::Vehicles2DClient::TopDownOptions options = vehicles.getDefaultTopDownOptions();
    options.position = {0.0F, 500.0F};
    const HaylenHandle added = vehicles.addTopDown(known.world, owner, options);
    push("first", vehicles.getInstance(known.world, added));
    push("second", vehicles.getInstance(known.world, added));
    EXPECT_EQ(fixture.lua("first.right = 1 return string.format('%s %s %.0f', tostring(first == second), tostring(first == car), first.body.position.y)"), "true false 500");
    EXPECT_FLOAT_EQ(vehicles.getInput(known.world, added).right, 1.0F);
    lifetimes.end(owner);
    EXPECT_EQ(fixture.lua("return string.format('%s %s', tostring(first.valid), tostring(car.valid))"), "false true");
}

} // namespace haylen::lua::physics2d
