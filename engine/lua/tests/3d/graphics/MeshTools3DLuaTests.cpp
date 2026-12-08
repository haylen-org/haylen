#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Changes mesh data with `graphics3d.meshTools` on the headless engine, with the tools that return at once and those that answer a promise from the workers.
class MeshTools3DLuaTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("m = require('haylen.math') async = require('async') graphics3d = require('haylen.graphics3d') tools = graphics3d.meshTools");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    bool waitFor(const std::string& expression) {
        return fixture.frameUntil([&] { return lua("return " + expression) == "true"; });
    }

    test::LuaFixture fixture;
};

TEST_F(MeshTools3DLuaTest, WeldsSimplifiesAndSubdividesMeshData) {
    fixture.runLua("box = graphics3d.primitives.box({tangents = false}) welded = tools.weld(box, {attributeTolerance = 10})");

    EXPECT_EQ(lua("return welded.vertexCount"), "8");
    EXPECT_EQ(lua("return tools.subdivide(welded, {scheme = 'catmullClark'}).indexCount"), "216");
    EXPECT_EQ(lua("local sphere = graphics3d.primitives.sphere({tangents = false}) local simple, error = tools.simplify(sphere, {ratio = 0.25, maxError = 0.1}) return tostring(simple.indexCount < sphere.indexCount) .. ' ' .. tostring(error >= 0)"), "true true");
    EXPECT_EQ(lua("return #tools.generateLods(graphics3d.primitives.sphere(), {levels = 2, maxError = 1}).lods"), "2");
}

TEST_F(MeshTools3DLuaTest, ReturnsListsAndUndoesStrokes) {
    EXPECT_EQ(lua("return table.concat(tools.stripToList({1, 2, 3, 4}), ' ')"), "1 2 3 3 2 4");
    EXPECT_EQ(lua("local hull = tools.convexHull({m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0), m.vec3(0, 0, 1), m.vec3(0.1, 0.1, 0.1)}) return hull.indexCount"), "12");
    EXPECT_EQ(lua("return #tools.samplePoints(graphics3d.primitives.sphere(), {count = 5, seed = 3})"), "5");

    fixture.runLua("function top(data) local most = -math.huge for _, position in ipairs(data:attribute('position')) do most = math.max(most, position.y) end return most end");
    fixture.runLua("sphere = graphics3d.primitives.sphere() before = top(sphere) undo = tools.sculpt(sphere, {center = m.vec3(0, 0.5, 0), radius = 0.3, strength = 0.2})");
    EXPECT_EQ(lua("return tostring(undo.vertexCount > 0) .. ' ' .. tostring(top(sphere) > before)"), "true true");
    fixture.runLua("tools.undo(sphere, undo)");
    EXPECT_EQ(lua("return tostring(top(sphere) == before)"), "true");
}

TEST_F(MeshTools3DLuaTest, RunsTheSlowToolsOnTheWorkers) {
    // clang-format off
    fixture.runLua(R"(
        done = false
        async.spawn(function()
            local welded = tools.weldAsync(graphics3d.primitives.box({tangents = false}), {attributeTolerance = 10}):await()
            local unwrapped = tools.unwrapAsync(graphics3d.primitives.box({tangents = false}), {resolution = 128}):await()
            result = welded.vertexCount .. ' ' .. tostring(unwrapped:has('uv1'))
            done = true
        end)
    )");
    // clang-format on

    ASSERT_TRUE(waitFor("done"));
    EXPECT_EQ(lua("return result"), "8 true");
}

} // namespace haylen::lua::graphics3d
