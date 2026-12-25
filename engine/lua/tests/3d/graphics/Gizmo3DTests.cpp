#include <gtest/gtest.h>

#include <string>

#include "support/LuaUiFixture.hpp"

namespace haylen::lua::graphics3d {

// Drives the transform gizmo and the view gizmo of `haylen.graphics3d` from Lua on the headless engine, through a camera at 5 meters on the z axis that looks at the origin of a world on a display of 1920 by 1080 units.
class Gizmo3DTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    void SetUp() override {
        getFixture().runLua("m = require('haylen.math') graphics3d = require('haylen.graphics3d') camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)}) nodesWorld = require('haylen.nodes').newWorld() world = graphics3d.renderWorld(nodesWorld)");
    }

    std::string lua(const std::string& source) {
        return getFixture().lua(source);
    }
};

TEST_F(Gizmo3DTest, CreatesGizmosWhoseOptionsAreTheirProperties) {
    getFixture().runLua("gizmo = graphics3d.newGizmo({world = world, modes = {'move', 'rotate'}, space = 'local', moveAxes = {y = false}, snap = {move = 0.25}, snapping = true, size = 80, position = m.vec3(1, 2, 3)})");
    EXPECT_EQ(lua("return string.format('%s %s %s %s %.2f %s %.0f %.0f', gizmo.mode, table.concat(gizmo.modes, ','), gizmo.space, tostring(gizmo.moveAxes.y), gizmo.snap.move, tostring(gizmo.snapping), gizmo.size, gizmo.position.x)"), "move move,rotate local false 0.25 true 80 1");
    EXPECT_EQ(lua("return tostring(rawequal(gizmo.world, world))"), "true");

    EXPECT_EQ(lua("gizmo.mode = 'rotate' gizmo.space = 'world' return gizmo.mode .. ' ' .. gizmo.space"), "rotate world");
    EXPECT_EQ(lua("gizmo:nextMode() local wrapped = gizmo.mode gizmo:nextMode() return wrapped .. ' ' .. gizmo.mode"), "move rotate");
    EXPECT_EQ(lua("gizmo.modes = {'scale'} return gizmo.mode"), "scale");
    EXPECT_EQ(lua("gizmo.rotation = m.fromAxisAngle(m.up(), 1) gizmo.scale = m.vec3(2, 2, 2) return string.format('%.0f', gizmo.scale.x)"), "2");
    EXPECT_EQ(lua("return tostring(gizmo.dragging) .. ' ' .. tostring(gizmo.held)"), "false nil");
}

TEST_F(Gizmo3DTest, RefusesOptionsItCannotUse) {
    EXPECT_NE(lua("graphics3d.newGizmo({colour = 1})").find("Unknown option \"colour\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newGizmo({moveAxes = {w = true}})").find("Unknown option \"w\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newGizmo({size = 0})").find("The size, the reach of the handles and the speed of steering of a gizmo must be finite numbers above 0."), std::string::npos);
    EXPECT_NE(lua("local gizmo = graphics3d.newGizmo({modes = {'move'}}) gizmo.mode = 'rotate'").find("A gizmo shows only a mode that it offers."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newGizmo({mode = 'spin'})").find("spin"), std::string::npos);
}

// A press on the dot at the center takes the press and drags the target across the view, a press elsewhere is left to the app, and a ray of the camera presses as the point does.
TEST_F(Gizmo3DTest, PressesAndDragsThroughTheCameraWithPointsAndRays) {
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

// A point that the pointer did not report since the window changed leaves the target where it is, and the drag goes on from the next one that it reports. The handle of an axis moves the target as far as the pointer goes in every part of the view.
TEST_F(Gizmo3DTest, HoldsTheTargetUntilThePointerReportsItsPlace) {
    getFixture().runLua("gizmo = graphics3d.newGizmo({world = world}) gizmo:press(camera, 1010, 540) gizmo:drag(camera, 1050, 540) kept = gizmo.position.x");
    ASSERT_EQ(lua("return gizmo.held .. ' ' .. tostring(kept > 0)"), "moveX true");
    EXPECT_EQ(lua("local moved = gizmo:drag(camera, 300, 540, {reported = false}) return tostring(moved) .. ' ' .. tostring(gizmo.position.x == kept)"), "false true");
    EXPECT_EQ(lua("local moved = gizmo:drag(camera, 700, 540, {reported = true}) return tostring(moved) .. ' ' .. tostring(gizmo.position.x == kept)"), "false true");
    EXPECT_EQ(lua("local moved = gizmo:drag(camera, 740, 540) return tostring(moved) .. ' ' .. tostring(math.abs(gizmo.position.x - 2 * kept) < 1e-3)"), "true true");
    EXPECT_NE(lua("gizmo:hit(camera, 960, 540, {reported = false})").find("Unknown option \"reported\"."), std::string::npos);
}

// The input of a frame drags the handles as the presses do, the default bindings read the devices, and the keys and sticks steer the picked handle.
TEST_F(Gizmo3DTest, FollowsTheInputOfAFrameAndSteers) {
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
TEST_F(Gizmo3DTest, AddsPointHandlesThatScriptsDrag) {
    getFixture().runLua("gizmo = graphics3d.newGizmo({world = world}) range = gizmo:addPointHandle({name = 'range', point = m.vec3(1.5, 0, 0), anchor = m.vec3(0, 0, 0), color = '#FFD24A'})");
    EXPECT_EQ(lua("return range.name .. ' ' .. range.point.x .. ' ' .. range.anchor.x"), "range 1.5 0.0");
    EXPECT_EQ(lua("local x, y = camera:project(range.point) return tostring(gizmo:press(camera, x, y)) .. ' ' .. gizmo.held"), "true range");
    EXPECT_EQ(lua("local x, y = camera:project(range.point) gizmo:drag(camera, x + 30, y) gizmo:release() return tostring(range.point.x > 1.5)"), "true");

    EXPECT_EQ(lua("range.anchor = nil return tostring(range.anchor)"), "nil");
    EXPECT_NE(lua("gizmo:addPointHandle({name = 'range'})").find("Another handle of the gizmo takes the name \"range\"."), std::string::npos);
    EXPECT_NE(lua("gizmo:addPointHandle({name = 'reach', along = 'x'})").find("Unknown option \"along\"."), std::string::npos);
    EXPECT_EQ(lua("return tostring(gizmo:removeHandle(range)) .. ' ' .. tostring(gizmo:removeHandle(range))"), "true false");
}

// A scripted handle that drags the range of a lamp along `x` is reached through its `distance`, drags through the travel of its context, hears the end of the drag, and draws the pieces it returns, while the cycle from its handler back to its gizmo stays collectable.
TEST_F(Gizmo3DTest, AddsScriptedHandlesThatMeasureDragAndDraw) {
    // clang-format off
    getFixture().runLua(R"(
        gizmo = graphics3d.newGizmo({world = world, modes = {'move', 'rotate'}})
        lamp = {range = 1.5, heard = {}}
        function lamp.tip() return m.vec3(lamp.range, 0, 0) end
        handler = gizmo:addHandle({
            name = 'lampRange',
            modes = {'move'},
            distance = function(context, ray) return context:pointDistance(ray, lamp.tip()) end,
            grabPoint = function(context) return context:project(lamp.tip()) end,
            begin = function(context, ray, steered) lamp.start, lamp.from = lamp.range, ray lamp.heard[#lamp.heard + 1] = 'begin' end,
            drag = function(context, ray)
                local travel = context:axisTravel(m.vec3(0, 0, 0), m.right(), lamp.from, ray)
                if not travel then return false end
                lamp.range = math.max(0.25, lamp.start + travel)
                return true
            end,
            finish = function() lamp.heard[#lamp.heard + 1] = 'finish' end,
            draw = function(context, state, opacity)
                lamp.drawn = state
                local radius = 6 * context:unitLength(lamp.tip())
                return {{shape = 'sphere', transform = m.compose(lamp.tip(), m.quat(), m.vec3(radius, radius, radius)), color = m.color(1, 0.84, 0.2, opacity)}}
            end,
        })
    )");
    // clang-format on
    EXPECT_EQ(lua("local x, y = camera:project(lamp.tip()) return tostring(handler.name) .. ' ' .. tostring(gizmo:hit(camera, x, y))"), "lampRange lampRange");
    EXPECT_EQ(lua("local x, y = camera:project(lamp.tip()) return tostring(gizmo:press(camera, x, y)) .. ' ' .. gizmo.held"), "true lampRange");
    EXPECT_EQ(lua("local x, y = camera:project(m.vec3(2.5, 0, 0)) return tostring(gizmo:drag(camera, x, y))"), "true");
    EXPECT_EQ(lua("gizmo:release() return string.format('%.2f %s', lamp.range, table.concat(lamp.heard, ' '))"), "2.50 begin finish");

    EXPECT_EQ(lua("gizmo:draw(camera) return tostring(lamp.drawn == 'idle' or lamp.drawn == 'hovered')"), "true");
    EXPECT_EQ(lua("gizmo.mode = 'rotate' local x, y = camera:project(lamp.tip()) return tostring(gizmo:hit(camera, x, y))"), "nil");

    getFixture().runLua("gizmo.mode = 'move' kept = nil handler.distance = function(context) kept = context return 0 end gizmo:hit(camera, 10, 10)");
    EXPECT_NE(lua("return kept.size").find("A gizmo context works only while the call of its handler runs."), std::string::npos);
    EXPECT_EQ(lua("return tostring(gizmo:removeHandle(handler)) .. ' ' .. tostring(gizmo:removeHandle(handler)) .. ' ' .. tostring(gizmo:hit(camera, 10, 10))"), "true false nil");

    EXPECT_EQ(lua("do local held = gizmo held:addHandle({name = 'again', distance = function() return held and 0 end, drag = function() end, draw = function() end}) end watch = setmetatable({gizmo = gizmo}, {__mode = 'v'}) gizmo = nil collectgarbage() collectgarbage() return tostring(watch.gizmo)"), "nil");
}

// A handler keeps its context after it asked the gizmo for something, and an error as a new mode ends its drag reaches the script that set the mode, which finds the gizmo in it.
TEST_F(Gizmo3DTest, GoesOnWhileAHandlerAsksTheGizmoAndAfterItsEndFailed) {
    // clang-format off
    getFixture().runLua(R"(
        gizmo = graphics3d.newGizmo({world = world})
        gizmo:addHandle({
            name = 'marker',
            distance = function() return 0 end,
            drag = function(context) gizmo:hit(camera, 960, 540) mode = context.mode return true end,
            draw = function() end,
            finish = function() error('The end failed.') end,
        })
        gizmo:press(camera, 100, 100)
        gizmo:drag(camera, 120, 100)
    )");
    EXPECT_EQ(lua("return mode"), "move");
    EXPECT_EQ(lua(R"(
        local ok, failure = pcall(function() gizmo.mode = 'rotate' end)
        return string.format('%s %s %s %s', tostring(ok), tostring(failure:find('The end failed.', 1, true) ~= nil), gizmo.mode, tostring(gizmo.dragging))
    )"), "false true rotate false");
    // clang-format on
}

// A handler without the functions that reach and show it, a handle whose name another takes, and pieces or answers of the wrong kind raise sentences that name them.
TEST_F(Gizmo3DTest, RefusesScriptedHandlesThatCannotWork) {
    getFixture().runLua("gizmo = graphics3d.newGizmo({world = world}) far = function() return 0 end");
    EXPECT_NE(lua("gizmo:addHandle({distance = far, drag = far, draw = far})").find("A gizmo handler needs a \"name\" that no other handle of the gizmo takes."), std::string::npos);
    EXPECT_NE(lua("gizmo:addHandle({name = 'cone', distance = far})").find("The gizmo handler \"cone\" needs the functions \"distance\", \"drag\" and \"draw\"."), std::string::npos);
    EXPECT_NE(lua("gizmo:addHandle({name = 'moveX', distance = far, drag = far, draw = far})").find("Another handle of the gizmo takes the name \"moveX\"."), std::string::npos);
    EXPECT_NE(lua("gizmo:addHandle({name = 'cone', distance = function() return -1 end, drag = far, draw = far}) gizmo:hit(camera, 10, 10)").find("The \"distance\" of the gizmo handle \"cone\" must return a number of 0 or more, or nil."), std::string::npos);
    EXPECT_NE(lua("local g = graphics3d.newGizmo({world = world}) g:addHandle({name = 'spot', distance = far, drag = far, draw = function() return {{shape = 'star'}} end}) g:draw(camera)").find("star"), std::string::npos);
    EXPECT_NE(lua("local g = graphics3d.newGizmo({world = world}) g:addHandle({name = 'spot', distance = far, drag = far, draw = function() return {{shape = 'cube', size = 2}} end}) g:draw(camera)").find("Unknown option \"size\"."), std::string::npos);
}

// The view gizmo lists its balls in its corner, names the axis under a tap, and an orbit control turns to look from that axis.
TEST_F(Gizmo3DTest, ShowsTheAxesAndTurnsAnOrbitToTheOneUnderATap) {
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
