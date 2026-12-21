#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Steers 3D cameras from Lua on the headless engine with the orbit, fly, follow and rail controls, the shake and the transition, through input tables of the app.
class CameraControl3DLuaTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("m = require('haylen.math') graphics3d = require('haylen.graphics3d') camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)})");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(CameraControl3DLuaTest, OrbitAndFlyMoveTheCameraFromInputTables) {
    fixture.runLua("orbit = graphics3d.newOrbitControl(camera, {smoothing = 0}) orbit:update(1 / 60, {rotate = m.vec2(100, 0)})");
    EXPECT_EQ(lua("return string.format('%.2f %s', camera.position:length(), tostring(math.abs(camera.position.x) > 0.1))"), "5.00 true");
    EXPECT_EQ(lua("orbit:update(1 / 60, {zoom = 1}) return string.format('%.2f', orbit.distance)"), "4.50");
    EXPECT_EQ(lua("orbit.distance = 3 orbit.target = m.vec3(1, 0, 0) orbit:update(1 / 60, {}) return string.format('%.2f %.2f', orbit.distance, orbit.target.x)"), "3.00 1.00");
    EXPECT_EQ(lua("local near = graphics3d.newCamera({position = m.vec3(0, 0, 5)}) local close = graphics3d.newOrbitControl(near, {distance = 2, smoothing = 0}) close:update(1 / 60, {}) return string.format('%.2f', near.position:length())"), "2.00");

    fixture.runLua("camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)}) fly = graphics3d.newFlyControl(camera, {speed = 2, smoothing = 0})");
    fixture.runLua("for _ = 1, 60 do fly:update(1 / 60, {move = m.vec3(0, 0, -1)}) end");
    EXPECT_EQ(lua("return string.format('%.2f', camera.position.z)"), "3.00");
}

TEST_F(CameraControl3DLuaTest, FollowCallsItsProbeAndFollowsAnObject) {
    // clang-format off
    fixture.runLua(R"(
        hero = {worldPosition = m.vec3(2, 0, 0)}
        follow = graphics3d.newFollowControl(camera, {distance = 4, margin = 0.2, probe = function(ray) return 1.2 end})
        follow.follow = hero
        follow:update(1 / 60, {})
    )");
    // clang-format on

    EXPECT_EQ(lua("return string.format('%.2f %.2f', follow.armLength, follow.target.x)"), "1.00 2.00");
}

TEST_F(CameraControl3DLuaTest, RailShakeAndTransitionMoveTheCamera) {
    fixture.runLua("rail = graphics3d.newRailControl(camera, m.spline3d({m.vec3(0, 0, 0), m.vec3(0, 0, -5), m.vec3(0, 0, -10)}), {speed = 2})");
    fixture.runLua("for _ = 1, 60 do rail:update(1 / 60, {move = m.vec3(0, 0, -1)}) end");
    EXPECT_EQ(lua("return string.format('%.2f', rail.distance)"), "2.00");
    EXPECT_EQ(lua("local watcher = graphics3d.newRailControl(graphics3d.newCamera(), m.spline3d({m.vec3(0, 0, 0), m.vec3(0, 0, -10)}), {follow = {worldPosition = m.vec3(3, 0, -4)}}) watcher:update(1 / 60, {}) return string.format('%.2f', watcher.target.x)"), "3.00");

    fixture.runLua("shake = graphics3d.newCameraShake({decay = 2}) shake:addTrauma(0.5) shake:apply(camera, 0.1)");
    EXPECT_EQ(lua("return string.format('%.2f', shake.trauma)"), "0.30");
    EXPECT_EQ(lua("shake.trauma = 0.2 return string.format('%.2f', shake.trauma)"), "0.20");

    fixture.runLua("transition = graphics3d.newCameraTransition(camera, {duration = 0.5}) for _ = 1, 40 do transition:apply(camera, 1 / 60) end");
    EXPECT_EQ(lua("return tostring(transition.finished) .. ' ' .. transition.progress"), "true 1.0");
    EXPECT_EQ(lua("return string.format('%.2f', graphics3d.framingDistance(camera, m.sphere3d(m.vec3(0, 0, 0), 1), 1, 0))"), "2.00");
}

TEST_F(CameraControl3DLuaTest, FramingPlacesTheCameraAndTheEdgesOfItsLensForAnAreaOfTheView) {
    fixture.runLua("framed = graphics3d.framing(camera, m.box3d(m.vec3(-1, -1, -1), m.vec3(1, 1, 1)), 2, {area = {x = 0.5, y = 0, width = 0.5, height = 1}, padding = 0})");
    EXPECT_EQ(lua("return string.format('%.2f %.2f %s', framed.target.x, framed.target.z, tostring(math.abs((framed.position - framed.target):length() - framed.distance) < 1e-4))"), "0.00 0.00 true");
    EXPECT_EQ(lua("return string.format('%.3f %.3f', math.tan(framed.edges.left) / math.tan(framed.edges.right), math.tan(framed.edges.top) / math.tan(framed.edges.bottom))"), "-3.000 -1.000");
    EXPECT_EQ(lua("camera.projection = 'frustum' camera.edges = framed.edges camera.position = framed.position local x, y = camera:project(framed.target, m.rect2d(0, 0, 200, 100)) return string.format('%.1f %.1f', x, y)"), "150.0 50.0");
    EXPECT_EQ(lua("local ok, message = pcall(graphics3d.framing, camera, m.box3d(m.vec3(-1, -1, -1), m.vec3(1, 1, 1)), 1, {margin = 1}) return message"), "Unknown option \"margin\".");
}

TEST_F(CameraControl3DLuaTest, OrbitKeepsItsTargetInsideTheBoxOfItsTargetBounds) {
    fixture.runLua("orbit = graphics3d.newOrbitControl(camera, {targetBounds = m.box3d({-1, 0, -1}, {1, 2, 1}), smoothing = 0}) orbit.target = m.vec3(4, 5, 0)");
    EXPECT_EQ(lua("return string.format('%.1f %.1f %.1f %.1f', orbit.target.x, orbit.target.y, orbit.targetBounds.max.x, orbit.targetBounds.min.y)"), "1.0 2.0 1.0 0.0");
    EXPECT_EQ(lua("orbit.targetBounds = nil orbit.target = m.vec3(4, 5, 0) return string.format('%.1f %s', orbit.target.x, tostring(orbit.targetBounds))"), "4.0 nil");
    EXPECT_EQ(lua("local ok, message = pcall(function() graphics3d.newFlyControl(camera).targetBounds = m.box3d({0, 0, 0}, {1, 1, 1}) end) return message:match('Only.*')"), "Only orbit controls have \"targetBounds\".");
}

} // namespace haylen::lua::graphics3d
