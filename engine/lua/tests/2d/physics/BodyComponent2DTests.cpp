#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::physics2d {

// Runs the `body2d` component of 2D nodes and the body that `physics2d.body` finds for it from Lua on the headless engine.
class BodyComponent2DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            nodes2d = require('haylen.nodes2d')
            physics2d = require('haylen.physics2d')
            nodesWorld = require('haylen.nodes').newWorld()
            world = physics2d.world(nodesWorld)
            ground = world:addBody({type = 'static', shape = physics2d.newBox({4000, 40}), position = {0, 320}})
            tree = nodes2d.tree(nodesWorld)
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    void run(int steps) {
        for (int step = 0; step < steps; ++step) {
            fixture.runLua("world:step(1 / 60)");
            fixture.frames(1);
        }
    }

    test::LuaFixture fixture;
};

// A crate of nodes falls onto the ground with its node, its body answers through `physics2d.body` once it built, and its properties take the names of their values.
TEST_F(BodyComponent2DTest, DropsACrateOfNodes) {
    // clang-format off
    fixture.runLua(R"(
        crate = tree:add({name = 'crate', x = 0, y = 100})
        component = crate:addComponent('body2d', {shape = 'box', size = {32, 32}, density = 2})
        before = tostring(physics2d.body(component))
    )");
    // clang-format on
    run(180);

    EXPECT_EQ(lua("local body = physics2d.body(component) return string.format('%s %s %s %s %s', before, tostring(crate.y > 280 and crate.y < 288), body.type, component:get('shape'), tostring(body == physics2d.body(component)))"), "nil true dynamic box true");
    EXPECT_EQ(lua("local hit = world:raycast(m.ray2d({0, 0}, {0, 1}, 1000)) return tostring(physics2d.node(hit.body) == crate) .. ' ' .. tostring(physics2d.node(world:raycast(m.ray2d({100, 0}, {0, 1}, 1000)).body))"), "true nil");
    EXPECT_EQ(lua("return component:get('sync') .. ' ' .. tree:add({}):addComponent('body2d', {type = 'kinematic', sync = 'body'}):get('sync')"), "type body");
    EXPECT_NE(lua("tree:add({}):addComponent('body2d', {sync = 'both'})").find("sync"), std::string::npos);
    EXPECT_NE(lua("tree:add({}):addComponent('body2d', {shape = 'compound'})").find("shape"), std::string::npos);
    EXPECT_NE(lua("tree:add({}):addComponent('body2d', {category = {'enemy'}})").find("enemy"), std::string::npos);
    EXPECT_NE(lua("physics2d.body(tree:add({}):addComponent('sprite2d'))").find("body2d"), std::string::npos);
}

// A chain of points makes the ground of a node, and a kinematic platform follows its node until the physics world of its world is destroyed.
TEST_F(BodyComponent2DTest, FollowsNodesUntilTheirPhysicsWorldIsDestroyed) {
    // clang-format off
    fixture.runLua(R"(
        hill = tree:add({name = 'hill', y = 200}):addComponent('body2d', {type = 'static', shape = 'chain', points = {{-100, 0}, {0, -20}, {100, 0}}})
        platform = tree:add({name = 'platform', x = 300, y = 100})
        lift = platform:addComponent('body2d', {type = 'kinematic', size = {96, 16}})
    )");
    // clang-format on
    run(1);
    EXPECT_EQ(lua("return physics2d.body(hill).shape.kind .. ' ' .. physics2d.body(lift).type"), "chain kinematic");

    fixture.runLua("platform.y = 60");
    run(3);
    EXPECT_EQ(lua("return string.format('%.0f', physics2d.body(lift).y)"), "60");

    fixture.runLua("world:destroy()");
    fixture.frames(1);
    EXPECT_EQ(lua("return tostring(physics2d.body(lift))"), "nil");
}

// A listener of the events of a body hears the other body with its node, the contact seen from its own body, and nothing once its connection ended.
TEST_F(BodyComponent2DTest, TellsWhatItsBodyMeets) {
    // clang-format off
    fixture.runLua(R"(
        plate = tree:add({name = 'plate', y = 200}):addComponent('body2d', {type = 'static', shape = 'box', size = {128, 32}})
        crate = tree:add({name = 'crate', y = 160}):addComponent('body2d', {shape = 'box', size = {32, 32}})
        meets, late = {}, 0
        events = physics2d.bodyEvents(crate)
        events:on('contactBegin', function(event)
            local own = event.body == physics2d.body(crate) and event.other == physics2d.body(plate)
            meets[#meets + 1] = string.format('%s %s %s', event.node.name, tostring(own), tostring(event.normal.y > 0.9 and #event.points > 0))
        end)
        events:on('contactBegin', function() late = late + 1 end):disconnect()
    )");
    // clang-format on
    run(60);

    EXPECT_EQ(lua("return table.concat(meets, ',') .. ' ' .. late .. ' ' .. tostring(events.component == crate)"), "plate true true 0 true");
    EXPECT_NE(lua("events:on('contact', print)").find("unknown value 'contact'"), std::string::npos);
}

} // namespace haylen::lua::physics2d
