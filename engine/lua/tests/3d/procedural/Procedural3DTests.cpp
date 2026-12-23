#include <gtest/gtest.h>

#include <chrono>
#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::procedural3d {

// Runs the generators of `haylen.procedural3d` from Lua on the headless engine.
class Procedural3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("procedural3d = require('haylen.procedural3d') m = require('haylen.math')");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // Runs an asynchronous call in a task and waits until it stores its result in the global `done`.
    void await(const std::string& call) {
        fixture.runLua("done = nil require('async').spawn(function() done = {(" + call + "):await()} end)");
        ASSERT_TRUE(fixture.frameUntil([this] { return lua("return done ~= nil") == "true"; }, std::chrono::seconds(10)));
    }

    test::LuaFixture fixture;
};

TEST_F(Procedural3DTest, DigsASolidAndBuildsItsSurface) {
    // clang-format off
    fixture.runLua(R"(
        field = procedural3d.newDistanceField({width = 17, height = 17, depth = 17, spacing = 0.5, origin = {-4, -4, -4}, edits = {
            {shape = 'sphere', radius = 3, relief = {seed = 3, frequency = 0.2, amplitude = 0.3, octaves = 2}},
            {operation = 'paint', shape = 'box', center = {0, 3, 0}, size = {8, 2, 8}, color = '#FF00FF00'},
        }})
        whole = procedural3d.surface(field, {method = 'marchingCubes'})
    )");
    // clang-format on
    EXPECT_EQ(lua("return field.width .. ' ' .. field.spacing .. ' ' .. field.band .. ' ' .. field.bounds.max.x .. ' ' .. #field:values()"), "17 0.5 2.0 4.0 4913");
    EXPECT_EQ(lua("return tostring(whole.vertexCount > 100 and whole:has('color') and whole:has('normal'))"), "true");

    // The job works on the solid as it was at the call, while the field goes on changing.
    fixture.runLua("later = procedural3d.surfaceAsync(field, {method = 'marchingCubes'}) hit = field:raycast(m.ray3d({0, 4, 0}, {0, -1, 0})) changed = field:apply({operation = 'subtract', shape = 'sphere', center = hit.point, radius = 1, blend = 0.5})");
    await("later");
    EXPECT_EQ(lua("return tostring(done[1].vertexCount == whole.vertexCount)"), "true");
    EXPECT_EQ(lua("return tostring(changed:contains(hit.point)) .. ' ' .. tostring(field:distanceAt(hit.point) > 0.5) .. ' ' .. tostring(field:distanceAt({9, 0, 0}))"), "true true nil");
    EXPECT_EQ(lua("return tostring(field:apply({shape = 'sphere', center = {90, 0, 0}, radius = 1})) .. ' ' .. tostring(procedural3d.surface(field, {region = m.box3d({3.5, 3.5, 3.5}, {4, 4, 4})}))"), "nil nil");
}

TEST_F(Procedural3DTest, TakesTheDistancesOfTheApp) {
    fixture.runLua("field = procedural3d.newDistanceField({width = 9, height = 9, depth = 9, spacing = 1}) field:fill(function(x, y, z) return y - 4.5 end) other = field:copy() other:setValues(field:values())");
    EXPECT_EQ(lua("return field:distanceAt({4, 6, 4}) .. ' ' .. other:distanceAt({4, 4, 4}) .. ' ' .. procedural3d.surface(other).box.max.y"), "1.5 -0.5 4.5");
    EXPECT_NE(lua("field:setValues({1, 2})").find("The distance field has 729 samples, but the list holds 2 distances."), std::string::npos);
    EXPECT_NE(lua("field:apply({shape = 'noise'})").find("needs a relief"), std::string::npos);
    EXPECT_NE(lua("field:apply({operation = 'paint'})").find("needs a color"), std::string::npos);
    EXPECT_NE(lua("field:apply({shape = 'sphere', relief = {speed = 1}})").find("Unknown option \"speed\"."), std::string::npos);
}

} // namespace haylen::lua::procedural3d
