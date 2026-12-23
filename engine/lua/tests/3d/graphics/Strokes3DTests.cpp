#include <gtest/gtest.h>

#include <string>

#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Adds lines and points to render worlds from Lua and draws them through a camera on the headless engine.
class Strokes3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            graphics3d = require('haylen.graphics3d')
            nodesWorld = require('haylen.nodes').newWorld()
            tree = require('haylen.nodes3d').tree(nodesWorld)
            world = graphics3d.renderWorld(nodesWorld)
            camera = graphics3d.newCamera({position = m.vec3(0, 0, 10), fieldOfView = math.pi / 2})
            view = m.rect2d(0, 0, 100, 100)
            path = {m.vec3(-2, 0, 0), m.vec3(2, 0, 0), m.vec3(2, 3, 0)}
            function aim(x, y) return m.ray3d(m.vec3(x, y, 5), m.vec3(0, 0, -1)) end
        )");
        // clang-format on
        ASSERT_TRUE(fixture.readShaders3D());
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // Draws the world for one frame and returns the instances that reached the view, or the first error.
    std::string draw() {
        lua("require('haylen.scene').clear() renderError = nil require('haylen.scene').push({render = function() local ok, message = pcall(graphics3d.render, world, camera) if not ok then renderError = message end end})");
        fixture.frames(1);
        const std::string error = lua("return tostring(renderError)");
        return error == "nil" ? std::to_string(fixture.engine().getService<haylen::graphics3d::Renderer3D>().getStats().instances) : error;
    }

    test::LuaFixture fixture;
};

// Lines take their points from tables or from a float buffer, change through their properties, share the points of other lines and leave the world with `remove`.
TEST_F(Strokes3DTest, ShowsLines) {
    fixture.runLua("line = world:addLines({points = path, width = 3, join = 'miter', cap = 'round', dashes = {4, 2}, color = {r = 1, g = 0, b = 0, a = 1}, pickable = true})");
    EXPECT_EQ(draw(), "1");
    EXPECT_EQ(lua("return line.pointCount .. ' ' .. line.width .. ' ' .. line.join .. ' ' .. line.cap .. ' ' .. #line.dashes .. ' ' .. tostring(line.screenSize) .. ' ' .. line.color.g"), "3 3.0 miter round 2 true 0.0");

    fixture.runLua("other = world:addLines({data = line, transform = m.compose({0, 1, 0})}) line.dashes = {} line.dashOffset = 1.5 line.join = 'bevel'");
    EXPECT_EQ(draw(), "2");
    EXPECT_EQ(lua("return other.pointCount .. ' ' .. #line.dashes .. ' ' .. line.dashOffset .. ' ' .. line.join"), "3 0 1.5 bevel");

    // The buffer has room for 4 points, and `count` says how many of them the line takes.
    fixture.runLua("buffer = require('haylen.collections').newFloatBuffer(12) for index = 1, 12 do buffer[index] = index % 3 == 1 and index or 0 end line:setData({points = buffer, count = 2})");
    EXPECT_EQ(draw(), "2");
    EXPECT_EQ(lua("return line.pointCount .. ' ' .. other.pointCount"), "2 3");

    EXPECT_EQ(lua("world:remove(line) return tostring(line.valid) .. ' ' .. tostring(world:contains(other))"), "false true");
    EXPECT_EQ(draw(), "1");
}

TEST_F(Strokes3DTest, RefusesLinesAndPointsThatNothingCanDraw) {
    EXPECT_NE(lua("world:addLines({points = path, starts = {0}})").find("count the points from 1"), std::string::npos);
    EXPECT_NE(lua("world:addLines({points = path, count = 4})").find("holds 3 entries, which is fewer than the \"count\" of 4"), std::string::npos);
    EXPECT_NE(lua("world:addLines({points = path, thickness = 4})").find("Unknown option \"thickness\"."), std::string::npos);
    EXPECT_NE(lua("world:addLines({points = path, join = 'sharp'})").find("sharp"), std::string::npos);
    EXPECT_NE(lua("world:addPoints({points = path, sizes = {1}})").find("sizes"), std::string::npos);
    EXPECT_NE(lua("world:addPoints({points = path, data = world:addPoints({points = path})})").find("take no \"points\" of their own"), std::string::npos);
    EXPECT_NE(lua("world:addLines({widths = {1, 2, 3}, data = world:addLines({points = path})})").find("take no \"widths\" of their own"), std::string::npos);
}

// A tap finds lines and points near it by a threshold in points of the screen or in meters, and a hit tells the segment or the point that it met, counted from 1.
TEST_F(Strokes3DTest, FindsLinesAndPointsNearARay) {
    fixture.runLua("line = world:addLines({points = path, width = 2, pickable = true}) stars = world:addPoints({points = {m.vec3(-4, -4, 0), m.vec3(4, -4, 0)}, size = 2, pickable = true})");
    EXPECT_EQ(draw(), "2");

    // From 10 meters, a view of 100 points shows a point of the screen as 0.2 meters.
    EXPECT_EQ(lua("return tostring(world:raycast(aim(0, 0.5), {camera = camera, viewSize = m.vec2(100, 100)}))"), "nil");
    EXPECT_EQ(lua("local hit = world:raycast(aim(0, 0.5), {camera = camera, viewSize = m.vec2(100, 100), screenThreshold = 2}) return tostring(hit.part == line) .. ' ' .. hit.triangle"), "true 1");
    EXPECT_EQ(lua("local hit = world:raycast(aim(2.4, 1), {threshold = 0.5}) return tostring(hit.part == line) .. ' ' .. hit.triangle"), "true 2");
    EXPECT_EQ(lua("local hit = world:raycast(aim(4.5, -4), {camera = camera, viewSize = m.vec2(100, 100), screenThreshold = 2}) return tostring(hit.part == stars) .. ' ' .. hit.triangle"), "true 2");
}

// The components `lines3d` and `points3d` show at their nodes, take their points from their options or from code, and answer the picks of the tree with their node.
TEST_F(Strokes3DTest, ShowsThemAtNodes) {
    // clang-format off
    fixture.runLua(R"(
        orbit = tree:add({name = 'orbit'})
        ring = orbit:addComponent('lines3d', {points = {m.vec3(-2, 0, 0), m.vec3(2, 0, 0)}, width = 2, pickable = true})
        cloud = tree:add({name = 'cloud', position = m.vec3(0, 5, 0)}):addComponent('points3d', {size = 4, pickable = true})
        graphics3d.setPointData(cloud, {points = {m.vec3(0, 0, 0)}, colors = {{r = 1, g = 1, b = 0, a = 1}}})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(draw(), "2");
    EXPECT_EQ(lua("return tostring(tree:pick(camera, 50, 53, {destination = view})) .. ' ' .. tree:pick(camera, 50, 53, {destination = view, screenThreshold = 4}).node.name"), "nil orbit");
    EXPECT_EQ(lua("return tree:pick(camera, 50, 25, {destination = view}).node.name"), "cloud");
    EXPECT_EQ(lua("local found = tree:pickRect(camera, m.rect2d(40, 45, 5, 10), {destination = view}) return #found .. ' ' .. found[1].name"), "1 orbit");

    fixture.runLua("graphics3d.setLineData(ring, {points = {m.vec3(0, -3, 0), m.vec3(1, -3, 0)}})");
    fixture.frames(1);
    EXPECT_EQ(lua("return tostring(tree:pick(camera, 50, 50, {destination = view})) .. ' ' .. tree:pick(camera, 52, 65, {destination = view}).node.name"), "nil orbit");
    EXPECT_NE(lua("graphics3d.setLineData(cloud, {points = path})").find("need a component of the type \"lines3d\""), std::string::npos);

    // Points from code stay while other values change, and points of the values leave with an empty list.
    fixture.runLua("ring:set('width', 4) cloud:set('points', {m.vec3(0, 0, 0)})");
    fixture.frames(1);
    EXPECT_EQ(draw(), "2");
    fixture.runLua("ring:set('points', {m.vec3(-2, 0, 0), m.vec3(2, 0, 0)}) ring:set('points', {}) cloud:set('points', {})");
    fixture.frames(1);
    EXPECT_EQ(draw(), "0");
}

} // namespace haylen::lua::graphics3d
