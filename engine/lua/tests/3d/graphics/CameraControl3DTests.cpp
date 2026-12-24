#include <gtest/gtest.h>

#include <cstdint>
#include <string>

#include "haylen/3d/graphics/CameraControl3DClient.hpp"
#include "haylen/3d/graphics/CameraControls3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/test/FakeGraphics3DCameraControl3D.hpp"
#include "support/LuaFixture.hpp"
#include "support/Owners.hpp"

namespace haylen::lua::graphics3d {

// Steers 3D cameras from Lua on the headless engine with the orbit, fly, follow and rail controls, the shake and the transition, through input tables of the app.
class CameraControl3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("m = require('haylen.math') graphics3d = require('haylen.graphics3d') camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)})");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(CameraControl3DTest, OrbitAndFlyMoveTheCameraFromInputTables) {
    fixture.runLua("orbit = graphics3d.newOrbitControl(camera, {smoothing = 0}) orbit:update(1 / 60, {rotate = m.vec2(100, 0)})");
    EXPECT_EQ(lua("return string.format('%.2f %s', camera.position:length(), tostring(math.abs(camera.position.x) > 0.1))"), "5.00 true");
    EXPECT_EQ(lua("orbit:update(1 / 60, {zoom = 1}) return string.format('%.2f', orbit.distance)"), "4.50");
    EXPECT_EQ(lua("orbit.distance = 3 orbit.target = m.vec3(1, 0, 0) orbit:update(1 / 60, {}) return string.format('%.2f %.2f', orbit.distance, orbit.target.x)"), "3.00 1.00");
    EXPECT_EQ(lua("local near = graphics3d.newCamera({position = m.vec3(0, 0, 5)}) local close = graphics3d.newOrbitControl(near, {distance = 2, smoothing = 0}) close:update(1 / 60, {}) return string.format('%.2f', near.position:length())"), "2.00");

    fixture.runLua("camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)}) fly = graphics3d.newFlyControl(camera, {speed = 2, smoothing = 0})");
    fixture.runLua("for _ = 1, 60 do fly:update(1 / 60, {move = m.vec3(0, 0, -1)}) end");
    EXPECT_EQ(lua("return string.format('%.2f', camera.position.z)"), "3.00");
}

TEST_F(CameraControl3DTest, FollowCallsItsProbeAndFollowsAnObject) {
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

TEST_F(CameraControl3DTest, RailShakeAndTransitionMoveTheCamera) {
    fixture.runLua("rail = graphics3d.newRailControl(camera, m.spline3d({m.vec3(0, 0, 0), m.vec3(0, 0, -5), m.vec3(0, 0, -10)}), {speed = 2})");
    fixture.runLua("for _ = 1, 60 do rail:update(1 / 60, {move = m.vec3(0, 0, -1)}) end");
    EXPECT_EQ(lua("return string.format('%.2f', rail.distance)"), "2.00");
    EXPECT_EQ(lua("local watcher = graphics3d.newRailControl(graphics3d.newCamera(), m.spline3d({m.vec3(0, 0, 0), m.vec3(0, 0, -10)}), {follow = {worldPosition = m.vec3(3, 0, -4)}}) watcher:update(1 / 60, {}) return string.format('%.2f', watcher.target.x)"), "3.00");

    fixture.runLua("shake = graphics3d.newCameraShake({decay = 2}) shake:addTrauma(0.5) shake:apply(camera, 0.1)");
    EXPECT_EQ(lua("return string.format('%.2f', shake.trauma)"), "0.30");
    EXPECT_EQ(lua("shake.trauma = 0.2 return string.format('%.2f', shake.trauma)"), "0.20");

    fixture.device().setAccessibilitySettings({.reducedMotion = true});
    fixture.frames(1);
    fixture.runLua("still = graphics3d.newCamera() shake.trauma = 1 shake:apply(still, 0.01)");
    EXPECT_EQ(lua("return tostring(still.rotation == graphics3d.newCamera().rotation)"), "true");
    EXPECT_EQ(lua("shake:apply(still, 0.01, {reducedMotion = false}) return tostring(still.rotation == graphics3d.newCamera().rotation)"), "false");

    fixture.runLua("transition = graphics3d.newCameraTransition(camera, {duration = 0.5}) for _ = 1, 40 do transition:apply(camera, 1 / 60) end");
    EXPECT_EQ(lua("return tostring(transition.finished) .. ' ' .. transition.progress"), "true 1.0");
    EXPECT_EQ(lua("local from = graphics3d.newCamera({position = {4, 0, 0}}) local glide = graphics3d.newCameraTransition(from) from:shiftOrigin({64, 0, 0}) glide:shiftOrigin({64, 0, 0}) glide:apply(from, 0) return from.position.x"), "-60.0");
    EXPECT_EQ(lua("return string.format('%.2f', graphics3d.framingDistance(camera, m.sphere3d(m.vec3(0, 0, 0), 1), 1, 0))"), "2.00");
}

TEST_F(CameraControl3DTest, FramingPlacesTheCameraAndTheEdgesOfItsLensForAnAreaOfTheView) {
    fixture.runLua("framed = graphics3d.framing(camera, m.box3d(m.vec3(-1, -1, -1), m.vec3(1, 1, 1)), 2, {area = {x = 0.5, y = 0, width = 0.5, height = 1}, padding = 0})");
    EXPECT_EQ(lua("return string.format('%.2f %.2f %s', framed.target.x, framed.target.z, tostring(math.abs((framed.position - framed.target):length() - framed.distance) < 1e-4))"), "0.00 0.00 true");
    EXPECT_EQ(lua("return string.format('%.3f %.3f', math.tan(framed.edges.left) / math.tan(framed.edges.right), math.tan(framed.edges.top) / math.tan(framed.edges.bottom))"), "-3.000 -1.000");
    EXPECT_EQ(lua("camera.projection = 'frustum' camera.edges = framed.edges camera.position = framed.position local x, y = camera:project(framed.target, m.rect2d(0, 0, 200, 100)) return string.format('%.1f %.1f', x, y)"), "150.0 50.0");
    EXPECT_EQ(lua("local ok, message = pcall(graphics3d.framing, camera, m.box3d(m.vec3(-1, -1, -1), m.vec3(1, 1, 1)), 1, {margin = 1}) return message"), "Unknown option \"margin\".");
}

TEST_F(CameraControl3DTest, OrbitKeepsItsTargetInsideTheBoxOfItsTargetBounds) {
    fixture.runLua("orbit = graphics3d.newOrbitControl(camera, {targetBounds = m.box3d({-1, 0, -1}, {1, 2, 1}), smoothing = 0}) orbit.target = m.vec3(4, 5, 0)");
    EXPECT_EQ(lua("return string.format('%.1f %.1f %.1f %.1f', orbit.target.x, orbit.target.y, orbit.targetBounds.max.x, orbit.targetBounds.min.y)"), "1.0 2.0 1.0 0.0");
    EXPECT_EQ(lua("orbit.targetBounds = nil orbit.target = m.vec3(4, 5, 0) return string.format('%.1f %s', orbit.target.x, tostring(orbit.targetBounds))"), "4.0 nil");
    EXPECT_EQ(lua("local ok, message = pcall(function() graphics3d.newFlyControl(camera).targetBounds = m.box3d({0, 0, 0}, {1, 1, 1}) end) return message:match('Only.*')"), "Only orbit controls have \"targetBounds\".");
}

TEST_F(CameraControl3DTest, FirstPersonBobsUnlessTheInputAsksForLessMotion) {
    fixture.runLua("function walk(reduced) local walker = graphics3d.newCamera({position = m.vec3(0, 1.7, 0)}) local fly = graphics3d.newFlyControl(walker, {mode = 'firstPerson', speed = 1.5, smoothing = 0, bobHeight = 0.05, stepLength = 0.75}) local top, bottom = 1.7, 1.7 for _ = 1, 120 do fly:update(1 / 60, {move = m.vec3(0, 0, -1), reducedMotion = reduced}) top, bottom = math.max(top, walker.position.y), math.min(bottom, walker.position.y) end return top - bottom end");
    EXPECT_EQ(lua("return tostring(walk(false) > 0.03) .. ' ' .. string.format('%.4f', walk(true))"), "true 0.0000");
}

TEST_F(CameraControl3DTest, ZoomGoesTowardAPointOfTheViewAndTheFreeFlightRolls) {
    fixture.runLua("orbit = graphics3d.newOrbitControl(camera, {smoothing = 0, view = m.rect2d(0, 0, 200, 100)}) orbit:update(1 / 60, {zoom = 2, focus = m.vec2(1, 0.5), aspect = 2})");
    EXPECT_EQ(lua("return string.format('%s %.0f %s', tostring(orbit.target.x > 0.1), orbit.view.width, tostring(math.abs(orbit.target.y) < 1e-4))"), "true 200 true");
    EXPECT_EQ(lua("orbit.view = nil return tostring(orbit.view)"), "nil");
    EXPECT_EQ(lua("local craft = graphics3d.newCamera() local fly = graphics3d.newFlyControl(craft, {mode = 'free', rollSpeed = 1, smoothing = 0}) fly:update(math.pi / 2, {roll = 1}) return string.format('%.2f', craft.up.x)"), "1.00");
}

TEST_F(CameraControl3DTest, OrbitSlidesToTheFramingOfABox) {
    fixture.runLua("box = m.box3d(m.vec3(-1, -1, -1), m.vec3(1, 1, 1)) orbit = graphics3d.newOrbitControl(camera, {smoothing = 0.1}) framed = graphics3d.framing(camera, box, 2, {area = {x = 0.5, y = 0, width = 0.5, height = 1}, padding = 0})");
    fixture.runLua("orbit:frame(box, 2, {area = {x = 0.5, y = 0, width = 0.5, height = 1}, padding = 0}) for _ = 1, 240 do orbit:update(1 / 60, {}) end");
    EXPECT_EQ(lua("return string.format('%s %s', camera.projection, tostring((camera.position - framed.position):length() < 1e-2))"), "frustum true");
    EXPECT_EQ(lua("local ok, message = pcall(function() graphics3d.newFlyControl(camera):frame(box, 2) end) return message:match('Only.*')"), "Only an orbit control slides to frame a box. Use \"graphics3d.framing\" to place the camera of another control.");
}

// A kind of a plugin takes its settings, the target and the input of the frame, moves the camera, and leaves it alone once the plugin removed the kind.
TEST_F(CameraControl3DTest, AControlOfAPluginMovesTheCameraByItsName) {
    using Client = haylen::graphics3d::CameraControl3DClient;
    std::string settings;
    test::FakeGraphics3DCameraControl3D dolly;
    // clang-format off
    dolly.answers.create = [&settings](const Client::Pose&, const Client::Options& options) {
        settings = options.settings;
        return std::uint64_t{7};
    };
    dolly.answers.update = [](std::uint64_t, const Client::Pose& pose, const Client::Input& input, float) {
        Client::Pose moved = pose;
        moved.position = input.targeted ? input.target + input.move : input.move;
        return moved;
    };
    // clang-format on
    const auto controls = fixture.engine().getClient<haylen::graphics3d::CameraControls3DClient>();
    const HaylenHandle added = controls.add("film-set.Dolly", dolly.getClient(), test::Owners::make(fixture.engine()));

    fixture.runLua("dolly = graphics3d.newCameraControl('film-set.Dolly', camera, {height = 2, target = m.vec3(1, 2, 3)}) dolly:update(1 / 60, {move = m.vec3(0, 0, 1)})");
    EXPECT_EQ(settings, "{\"height\":2}");
    EXPECT_EQ(lua("return string.format('%.0f %.0f %.0f %.0f', camera.position.x, camera.position.y, camera.position.z, dolly.target.x)"), "1 2 4 1");

    haylen::math::DVec3 told;
    dolly.answers.shiftOrigin = [&told](std::uint64_t, const haylen::math::DVec3& offset) { told = offset; };
    fixture.runLua("dolly:shiftOrigin({64, 0, 0})");
    EXPECT_EQ(told, (haylen::math::DVec3{64.0, 0.0, 0.0}));
    EXPECT_EQ(lua("return camera.position.x .. ' ' .. dolly.target.x"), "-63.0 -63.0");
    fixture.runLua("dolly:shiftOrigin({-64, 0, 0})");

    controls.remove(added);
    fixture.runLua("dolly.target = nil dolly:update(1 / 60, {move = m.vec3(5, 5, 5)})");
    EXPECT_EQ(lua("return string.format('%.0f %.0f %.0f', camera.position.x, camera.position.y, camera.position.z)"), "1 2 4");
    EXPECT_EQ(lua("local ok, message = pcall(graphics3d.newCameraControl, 'film-set.Dolly', camera) return tostring(ok)"), "false");
}

} // namespace haylen::lua::graphics3d
