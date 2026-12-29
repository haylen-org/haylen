#include <gtest/gtest.h>

#include <chrono>
#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics2d {

class DistanceField2DTest : public ::testing::Test {
  protected:
    DistanceField2DTest() {
        // clang-format off
        fixture.runLua(R"(
            graphics = require('haylen.graphics')
            graphics2d = require('haylen.graphics2d')
            lighting2d = require('haylen.lighting2d')
            particles2d = require('haylen.particles2d')
            field = graphics2d.newDistanceField({area = {0, 0, 100, 100}, columns = 100, rows = 100})
            function measure(at)
                return string.format('%.1f', field:distanceAt(at))
            end
        )");
        // clang-format on
    }

    [[nodiscard]] std::string lua(const std::string& code) {
        return fixture.lua(code);
    }

    // Runs an asynchronous call in a task and waits until it stores its result in the global `done`.
    void await(const std::string& call) {
        fixture.runLua("done = nil require('async').spawn(function() done = {" + call + ":await()} end)");
        ASSERT_TRUE(fixture.frameUntil([this] { return lua("return done ~= nil") == "true"; }, std::chrono::seconds(10)));
    }

    test::LuaFixture fixture;
};

// A field measures occluders, circles and boxes, gives the distance and the normal at a point, and draws with its style once it built.
TEST_F(DistanceField2DTest, MeasuresShapesAndDrawsThem) {
    // clang-format off
    fixture.runLua(R"(
        field:build({
            circles = {{center = {50, 50}, radius = 20}},
            boxes = {{5, 5, 10, 10}},
            occluders = {lighting2d.newOccluder({points = {80, 80, 90, 80, 90, 90}}), {points = {{70, 10}, {90, 10}}, closed = false}},
        })
        require('haylen.scene').push({render = function()
            graphics2d.beginScreen()
            graphics2d.drawDistanceField(field, {fill = '#203040FF', outlineColor = '#FFFFFFFF', outlineWidth = 2, glowColor = '#FF808080', glowRadius = 8, layer = 2})
            graphics2d.drawDistanceField(field, {light = {10, 90}, shadowColor = '#99000000', softness = 0.2})
        end})
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    EXPECT_EQ(lua("return measure({50.5, 50.5}) .. ' ' .. measure({80.5, 50.5}) .. ' ' .. measure({10.5, 10.5}) .. ' ' .. measure({80.5, 15.5})"), "-19.3 10.5 -4.5 5.5");
    EXPECT_EQ(lua("local normal = field:normalAt({80.5, 50}) return tostring(normal.x > 0.99 and math.abs(normal.y) < 0.01)"), "true");
    EXPECT_EQ(lua("return field.columns .. ' ' .. field.rows .. ' ' .. field.area.width .. ' ' .. field.cellSize.x .. ' ' .. tostring(field.texture ~= nil)"), "100 100 100.0 1.0 true");
}

// A field builds on the task pool and takes the result on the frame thread, and an emitter collides with it.
TEST_F(DistanceField2DTest, BuildsInTheBackgroundAndStopsParticles) {
    await("field:buildAsync({boxes = {{60, 0, 20, 100}}})");
    EXPECT_EQ(lua("return tostring(done[1] == field) .. ' ' .. measure({50.5, 50.5})"), "true 9.5");

    // A build that began before another one never takes its place, whichever of them ends first.
    await("(function() local older = field:buildAsync({boxes = {{0, 0, 5, 100}}}) field:build({boxes = {{60, 0, 20, 100}}}) return older end)()");
    EXPECT_EQ(lua("return tostring(done[1] == field) .. ' ' .. measure({50.5, 50.5})"), "true 9.5");

    // clang-format off
    fixture.runLua(R"(
        spray = particles2d.newEmitter({texture = graphics.whiteTexture(), rate = 0, lifetime = 10, speed = 300, direction = 0, spread = 0, startSize = 20, endSize = 20, collision = {type = 'field', result = 'stick'}})
        spray.y = 50
        spray:setCollisionField(field)
        spray:burst(1)
        for step = 1, 20 do
            spray:update(0.05)
        end
    )");
    // clang-format on
    EXPECT_EQ(lua("return string.format('%.1f', spray:positions()[1].x) .. ' ' .. spray.config.collision.type"), "50.0 field");
    EXPECT_EQ(lua("spray:setCollisionField(nil) return 'cleared'"), "cleared");
}

TEST_F(DistanceField2DTest, NamesWhatItCannotMeasureOrDraw) {
    EXPECT_NE(lua("graphics2d.newDistanceField({area = {0, 0, 0, 10}})").find("A distance field needs an area with a width and a height."), std::string::npos);
    EXPECT_NE(lua("graphics2d.newDistanceField({area = {0, 0, 10, 10}, columns = 1})").find("A distance field has from 2 to 2048 columns and rows, while it was given 1 by 256."), std::string::npos);
    EXPECT_NE(lua("graphics2d.newDistanceField({area = {0, 0, 10, 10}, size = 4})").find("Unknown option \"size\""), std::string::npos);
    EXPECT_NE(lua("field:build({circles = {{center = {0, 0}, radius = 0}}})").find("A circle of a distance field needs a center of finite numbers and a positive radius."), std::string::npos);
    EXPECT_NE(lua("field:build({spheres = {}})").find("Unknown option \"spheres\""), std::string::npos);
    EXPECT_NE(lua("graphics2d.beginScreen() graphics2d.drawDistanceField(field)").find("A distance field draws once its texture is on the device."), std::string::npos);
    EXPECT_NE(lua("field:build({}) graphics2d.beginScreen() graphics2d.drawDistanceField(field, {softness = 0})").find("The softness of the shadows of a distance field draw must be positive."), std::string::npos);
    EXPECT_NE(lua("field:build({}) graphics2d.beginScreen() graphics2d.drawDistanceField(field, {glow = 2})").find("Unknown option \"glow\""), std::string::npos);
}

} // namespace haylen::lua::graphics2d
