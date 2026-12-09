#include <gtest/gtest.h>

#include <string>

#include "support/LuaUiFixture.hpp"

namespace haylen::lua::graphics3d {

// Drives the transform gizmo and the view gizmo of `haylen.graphics3d` from Lua on the headless engine, through a camera at 5 meters on the z axis that looks at the origin of a world on a display of 1920 by 1080 units.
class Gizmo3DLuaTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    void SetUp() override {
        getFixture().runLua("m = require('haylen.math') graphics3d = require('haylen.graphics3d') camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)}) world = graphics3d.newRenderWorld()");
    }

    std::string lua(const std::string& source) {
        return getFixture().lua(source);
    }
};

TEST_F(Gizmo3DLuaTest, CreatesGizmosWhoseOptionsAreTheirProperties) {
    getFixture().runLua("gizmo = graphics3d.newGizmo({world = world, modes = {'move', 'rotate'}, space = 'local', moveAxes = {y = false}, snap = {move = 0.25}, snapping = true, size = 80, position = m.vec3(1, 2, 3)})");
    EXPECT_EQ(lua("return string.format('%s %s %s %s %.2f %s %.0f %.0f', gizmo.mode, table.concat(gizmo.modes, ','), gizmo.space, tostring(gizmo.moveAxes.y), gizmo.snap.move, tostring(gizmo.snapping), gizmo.size, gizmo.position.x)"), "move move,rotate local false 0.25 true 80 1");
    EXPECT_EQ(lua("return tostring(rawequal(gizmo.world, world))"), "true");

    EXPECT_EQ(lua("gizmo.mode = 'rotate' gizmo.space = 'world' return gizmo.mode .. ' ' .. gizmo.space"), "rotate world");
    EXPECT_EQ(lua("gizmo.modes = {'scale'} return gizmo.mode"), "scale");
    EXPECT_EQ(lua("gizmo.rotation = m.fromAxisAngle(m.up(), 1) gizmo.scale = m.vec3(2, 2, 2) return string.format('%.0f', gizmo.scale.x)"), "2");
    EXPECT_EQ(lua("return tostring(gizmo.dragging) .. ' ' .. tostring(gizmo.held)"), "false nil");
}

TEST_F(Gizmo3DLuaTest, RefusesOptionsItCannotUse) {
    EXPECT_NE(lua("graphics3d.newGizmo({colour = 1})").find("Unknown option \"colour\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newGizmo({moveAxes = {w = true}})").find("Unknown option \"w\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newGizmo({size = 0})").find("The size, the reach of the handles and the speed of steering of a gizmo must be finite numbers above 0."), std::string::npos);
    EXPECT_NE(lua("local gizmo = graphics3d.newGizmo({modes = {'move'}}) gizmo.mode = 'rotate'").find("A gizmo shows only a mode that it offers."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newGizmo({mode = 'spin'})").find("spin"), std::string::npos);
}

// A press on the dot at the center takes the press and drags the target across the view, a press elsewhere is left to the app, and a ray of the camera presses as the point does.
TEST_F(Gizmo3DLuaTest, PressesAndDragsThroughTheCameraWithPointsAndRays) {
    getFixture().runLua("gizmo = graphics3d.newGizmo({world = world})");
    EXPECT_EQ(lua("return tostring(gizmo:press(camera, 100, 100))"), "false");
    EXPECT_EQ(lua("return tostring(gizmo:hit(camera, 960, 540))"), "moveView");
    EXPECT_EQ(lua("return tostring(gizmo:press(camera, 960, 540)) .. ' ' .. gizmo.held"), "true moveView");
    EXPECT_EQ(lua("return tostring(gizmo:drag(camera, 1000, 540))"), "true");
    EXPECT_EQ(lua("gizmo:release() return string.format('%s %s %s', tostring(gizmo.dragging), tostring(gizmo.position.x > 0), tostring(math.abs(gizmo.position.y) < 1e-4))"), "false true true");

    getFixture().runLua("gizmo.position = m.vec3(0, 0, 0)");
    EXPECT_EQ(lua("return tostring(gizmo:press(camera, camera:ray(960, 540), {touch = true}))"), "true");
    EXPECT_EQ(lua("gizmo:drag(camera, camera:ray(960, 500)) gizmo:release() return tostring(gizmo.position.y > 0)"), "true");
}

// The input of a frame drags the handles as the presses do, the default bindings read the devices, and the keys and sticks steer the picked handle.
TEST_F(Gizmo3DLuaTest, FollowsTheInputOfAFrameAndSteers) {
    getFixture().runLua("gizmo = graphics3d.newGizmo({world = world})");
    // clang-format off
    EXPECT_EQ(lua(R"(
        gizmo:update(camera, 1 / 60, {pointer = m.vec2(960, 540), down = true})
        local moved = gizmo:update(camera, 1 / 60, {pointer = m.vec2(1000, 540), down = true})
        gizmo:update(camera, 1 / 60, {pointer = m.vec2(1000, 540), down = false})
        return tostring(moved) .. ' ' .. tostring(gizmo.position.x > 0)
    )"), "true true");
    // clang-format on

    EXPECT_EQ(lua("local input = gizmo:readInput({gamepad = 1}) return tostring(input.down) .. ' ' .. tostring(input.nextMode)"), "false false");
    EXPECT_EQ(lua("return tostring(gizmo:update(camera, 1 / 60))"), "false");
    EXPECT_EQ(lua("gizmo.position = m.vec3(0, 0, 0) local moved = gizmo:steer(camera, 20, 0) return tostring(moved) .. ' ' .. gizmo.held .. ' ' .. tostring(gizmo.steering)"), "true moveX true");
    EXPECT_EQ(lua("gizmo:release() gizmo:focusNext(camera) return gizmo.focus"), "moveY");
    EXPECT_NE(lua("gizmo:readInput({gamepad = 0})").find("counts the gamepads from 1"), std::string::npos);
    EXPECT_NE(lua("gizmo:update(camera, 1 / 60, {pointr = 1})").find("Unknown option \"pointr\"."), std::string::npos);
}

// A point handle of a script is reached and dragged like the handles of the gizmo, and its point reads back where the drag left it.
TEST_F(Gizmo3DLuaTest, AddsPointHandlesThatScriptsDrag) {
    getFixture().runLua("gizmo = graphics3d.newGizmo({world = world}) range = gizmo:addPointHandle({name = 'range', point = m.vec3(1.5, 0, 0), anchor = m.vec3(0, 0, 0), color = '#FFD24A'})");
    EXPECT_EQ(lua("return range.name .. ' ' .. range.point.x .. ' ' .. range.anchor.x"), "range 1.5 0.0");
    EXPECT_EQ(lua("local x, y = camera:project(range.point) return tostring(gizmo:press(camera, x, y)) .. ' ' .. gizmo.held"), "true range");
    EXPECT_EQ(lua("local x, y = camera:project(range.point) gizmo:drag(camera, x + 30, y) gizmo:release() return tostring(range.point.x > 1.5)"), "true");

    EXPECT_EQ(lua("range.anchor = nil return tostring(range.anchor)"), "nil");
    EXPECT_NE(lua("gizmo:addPointHandle({name = 'range'})").find("Another handle of the gizmo takes the name \"range\"."), std::string::npos);
    EXPECT_NE(lua("gizmo:addPointHandle({name = 'reach', along = 'x'})").find("Unknown option \"along\"."), std::string::npos);
    EXPECT_EQ(lua("return tostring(gizmo:removeHandle(range)) .. ' ' .. tostring(gizmo:removeHandle(range))"), "true false");
}

// The view gizmo lists its balls in its corner, names the axis under a tap, and an orbit control turns to look from that axis.
TEST_F(Gizmo3DLuaTest, ShowsTheAxesAndTurnsAnOrbitToTheOneUnderATap) {
    getFixture().runLua("axes = graphics3d.newViewGizmo({corner = 'bottomLeft', size = 120})");
    EXPECT_EQ(lua("return axes.corner .. ' ' .. axes.size"), "bottomLeft 120.0");
    EXPECT_EQ(lua("local list = axes:axes(camera) return #list .. ' ' .. list[#list].label .. ' ' .. tostring(list[1].positive)"), "6 z false");
    // clang-format off
    EXPECT_EQ(lua(R"(
        for _, axis in ipairs(axes:axes(camera)) do
            if axis.label == 'x' then
                local direction = axes:pick(camera, axis.x, axis.y)
                return string.format('%.0f %.0f %.0f', direction.x, direction.y, direction.z)
            end
        end
    )"), "1 0 0");
    // clang-format on
    EXPECT_EQ(lua("return tostring(axes:pick(camera, 960, 540))"), "nil");

    // The gizmo draws in the render hook of a scene, after the view of its camera, and refuses to draw outside a frame.
    lua("renderError = nil require('haylen.scene').push({render = function() local ok, message = pcall(function() graphics3d.render(world, camera) axes:render(camera) end) if not ok then renderError = message end end})");
    frames(1);
    EXPECT_EQ(lua("return tostring(renderError)"), "nil");
    EXPECT_NE(lua("axes:render(camera)").find("A 3D view draws only while the frame draws"), std::string::npos);
    EXPECT_EQ(lua("local orbit = graphics3d.newOrbitControl(camera, {smoothing = 0}) orbit:lookFrom(m.vec3(1, 0, 0)) orbit:update(1 / 60, {}) return string.format('%.2f', camera.forward.x)"), "-1.00");
    EXPECT_NE(lua("graphics3d.newViewGizmo({corner = 'middle'})").find("middle"), std::string::npos);
}

} // namespace haylen::lua::graphics3d
