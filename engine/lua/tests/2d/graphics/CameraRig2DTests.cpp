#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics2d {

class CameraRig2DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("graphics2d = require('haylen.graphics2d') camera = graphics2d.newCamera()");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(CameraRig2DTest, FollowsThroughItsDeadZoneAndProperties) {
    lua("rig = graphics2d.newCameraRig('follow', camera, {deadZone = {100, 60}}) rig:snapTo(0, 0)");
    EXPECT_EQ(lua("return rig.kind .. ' ' .. tostring(rig.camera == camera)"), "follow true");

    // A target inside the dead zone leaves the camera in place, and one past its edge moves it by the overshoot.
    EXPECT_EQ(lua("rig:update(40, 25, 1) return rig.deadZone.x .. ' ' .. rig.deadZone.y .. ' ' .. camera.x .. ',' .. camera.y"), "100.0 60.0 0.0,0.0");
    EXPECT_EQ(lua("rig:update(70, 25, 1) return camera.x .. ',' .. camera.y"), "20.0,0.0");

    // Smoothing, drag margins and look-ahead are properties.
    lua("rig.smoothing = 'positionAndLimits' rig.smoothingSpeed = 2");
    lua("rig.dragHorizontal = true rig.dragVertical = true rig.dragMargins = {0.125, 0.25, 0.5, 0.75} rig.dragOffset = {0.5, 0} rig.lookAheadTime = 0.2 rig.maxLookAhead = 50 rig.lookAheadSmoothingSpeed = 6");
    EXPECT_EQ(lua("local d = rig.dragMargins return d.left .. d.top .. d.right .. d.bottom .. ' ' .. rig.dragOffset.x .. ' ' .. rig.maxLookAhead .. ' ' .. rig.smoothingSpeed .. rig.smoothing"), "0.1250.250.50.75 0.5 50.0 2.0positionAndLimits");
    lua("rig:align() rig:resetSmoothing() rig:frame({{0, 0}, {100, 100}}, 10, 0.1)");
    EXPECT_NE(lua("return camera.zoom.x"), "1.0");

    // A dead zone or drag margins below zero never reach the rig, which keeps a place to rest.
    EXPECT_NE(lua("rig.deadZone = {-20, 0}").find("The dead zone of a camera rig cannot be negative."), std::string::npos);
    EXPECT_NE(lua("rig.dragMargins = {0.2, -0.1, 0.2, 0.2}").find("The drag margins of a camera rig cannot be negative."), std::string::npos);
    EXPECT_NE(lua("graphics2d.newCameraRig('follow', camera, {deadZone = {-1, 0}})").find("The dead zone of a camera rig cannot be negative."), std::string::npos);
    EXPECT_EQ(lua("return rig.deadZone.x"), "100.0");

    // Seconds that are not finite or go back never reach the view.
    for (const char* call : {"rig:update(0, 0, 1 / 0)", "rig:frame({{0, 0}}, 0, 0 / 0)"}) {
        EXPECT_NE(lua(call).find("A camera moves forward by a number of seconds that is finite and not negative."), std::string::npos) << call;
    }

    EXPECT_NE(lua("rig:frame({}, 0, 1)").find("Framing needs at least one point."), std::string::npos);
    EXPECT_NE(lua("rig.kind = 'rail'").find("no writable property \"kind\""), std::string::npos);
}

TEST_F(CameraRig2DTest, HoldsTheZonesAndTheRailOfItsKind) {
    // clang-format off
    fixture.runLua(R"(
        zones = graphics2d.newCameraRig('zones', camera, {limits = {0, 0, 3000, 1000}, blendTime = 0, zones = {
            {name = 'cave', area = {0, 0, 500, 400}, zoom = 2, offset = {0, -10}},
            {name = 'peak', area = {400, 0, 300, 300}, limits = {400, -200, 300, 500}, priority = 1},
        }})
        zones:update(100, 100, 1 / 60)
        first = zones.zone .. ' ' .. camera.zoom.x .. ' ' .. camera.offset.y
        zones:update(450, 100, 1 / 60)
        second = zones.zone .. ' ' .. camera.limits.y
        zones:update(1500, 900, 1 / 60)
        third = tostring(zones.zone) .. ' ' .. zones.zoneCount
        zones:addZone({name = 'shore', area = {0, 0, 10, 10}})
        zones:removeZone('cave')
        fourth = zones.zoneCount
        zones:clearZones()
        zones.blendTime = 0.25
        rail = graphics2d.newCameraRig('rail', graphics2d.newCamera(), {rail = {0, 500, 3000, 500}})
        rail:update(1500, 900, 1 / 60)
        local x, y = rail:project(10, 20)
        fifth = rail.camera.y .. ' ' .. x .. ',' .. y
    )");
    // clang-format on
    EXPECT_EQ(lua("return first .. ' | ' .. second .. ' | ' .. third .. ' | ' .. fourth .. ' ' .. zones.zoneCount .. ' ' .. zones.blendTime .. ' | ' .. fifth"), "cave 2.0 -10.0 | peak -200.0 | nil 2 | 2 0 0.25 | 500.0 10.0,500.0");

    EXPECT_NE(lua("graphics2d.newCameraRig('zones', camera, {zones = {{name = 'x', area = {0, 0, 0, 0}}}})").find("A camera zone needs a name and an area of a positive size."), std::string::npos);
    EXPECT_NE(lua("graphics2d.newCameraRig('zones', camera, {zones = 1})").find("The option \"zones\" of \"newCameraRig\" is invalid: table expected, got number."), std::string::npos);
    EXPECT_NE(lua("zones:addZone({name = 'x', area = {0, 0, 1, 1}, size = 3})").find("Unknown option \"size\"."), std::string::npos);
    EXPECT_NE(lua("zones.blendTime = -1").find("A camera rig needs a blend time of zero or more and a positive zoom."), std::string::npos);
    EXPECT_NE(lua("rail:setRail({1, 2})").find("A camera rail needs two points or more."), std::string::npos);

    // Each kind takes the options of what it has, and the zones and the rail belong to their kinds alone.
    EXPECT_NE(lua("graphics2d.newCameraRig('follow', camera, {zones = {}})").find("Unknown option \"zones\"."), std::string::npos);
    EXPECT_NE(lua("graphics2d.newCameraRig('zones', camera, {rail = {0, 0, 1, 1}})").find("Unknown option \"rail\"."), std::string::npos);
    EXPECT_NE(lua("graphics2d.newCameraRig('rail', camera, {speed = 1})").find("Unknown option \"speed\"."), std::string::npos);
    EXPECT_NE(lua("graphics2d.newCameraRig('dolly', camera)").find("dolly"), std::string::npos);
    EXPECT_NE(lua("rail:addZone({name = 'x', area = {0, 0, 1, 1}})").find("Only a camera rig of the kind \"zones\" has zones."), std::string::npos);
    EXPECT_NE(lua("zones:setRail({0, 0, 1, 1})").find("Only a camera rig of the kind \"rail\" has a rail."), std::string::npos);
    EXPECT_NE(lua("zones:frame({{0, 0}}, 0, 1)").find("Only a camera rig of the kind \"follow\" frames points."), std::string::npos);
}

TEST_F(CameraRig2DTest, ReadsAndChangesItsOptionsAndZones) {
    // clang-format off
    fixture.runLua(R"(
        rig = graphics2d.newCameraRig('zones', camera, {limits = {0, 0, 3000, 1000}, zoom = 2, zones = {{name = 'cave', area = {0, 0, 500, 400}, zoom = 3}}})
        rig:configure({blendTime = 0.25, deadZone = {10, 20}, zones = {{name = 'peak', area = {0, 0, 10, 10}}, {name = 'shore', area = {0, 0, 20, 20}, priority = 2}}})
        local options = rig.options
        first = options.blendTime .. ' ' .. options.zoom.x .. ' ' .. options.limits.width .. ' ' .. options.deadZone.y .. ' ' .. #options.zones .. ' ' .. options.zones[1].name
        copy = graphics2d.newCameraRig('zones', graphics2d.newCamera(), rig.options)
        second = copy.zoneCount .. ' ' .. copy.zones[2].name .. ' ' .. tostring(copy.zones[2].limits) .. ' ' .. copy.zones[2].priority .. ' ' .. tostring(copy.zones[2].zoom)
        rail = graphics2d.newCameraRig('rail', graphics2d.newCamera(), {rail = {0, 500, 3000, 500}})
        third = table.concat(rail.options.rail, ',') .. ' ' .. tostring(graphics2d.newCameraRig('follow', camera).options.zones)
    )");
    // clang-format on
    EXPECT_EQ(lua("return first .. ' | ' .. second .. ' | ' .. third"), "0.25 2.0 3000.0 20.0 2 peak | 2 shore nil 2 nil | 0.0,500.0,3000.0,500.0 nil");
    EXPECT_NE(lua("rail:configure({zones = {}})").find("Unknown option \"zones\"."), std::string::npos);
    EXPECT_NE(lua("rig:configure({deadZone = {-1, 0}})").find("The dead zone of a camera rig cannot be negative."), std::string::npos);
    EXPECT_NE(lua("rig:configure({blendTime = 1, zones = {{name = 'cliff', area = {0, 0, 10, 10}}, {name = 'bay'}}})").find("A camera zone needs a name and an area of a positive size."), std::string::npos);
    EXPECT_EQ(lua("return rig.deadZone.x .. ' ' .. rig.blendTime .. ' ' .. rig.zones[1].name .. ' ' .. rig.zoneCount"), "10.0 0.25 peak 2");
}

// The rig keeps its camera alive while the app holds only the rig.
TEST_F(CameraRig2DTest, KeepsItsCameraAlive) {
    lua("rig = graphics2d.newCameraRig('follow', graphics2d.newCamera()) collectgarbage() collectgarbage()");
    EXPECT_EQ(lua("rig:snapTo(30, 40) rig:update(30, 40, 0.1) return rig.camera.x .. ',' .. rig.camera.y"), "30.0,40.0");
}

TEST_F(CameraRig2DTest, DrawsItsDebugShapes) {
    // clang-format off
    fixture.runLua(R"(
        rig = graphics2d.newCameraRig('follow', camera, {deadZone = {40, 40}})
        rig:update(10, 10, 0.1)
        require('haylen.scene').push({render = function()
            graphics2d.beginWorld(camera)
            camera:drawDebug({layer = 5})
            rig:drawDebug({layer = 5})
        end})
    )");
    // clang-format on
    fixture.frames(1);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(lua("return graphics2d.stats().vertices"), "72");
}

} // namespace haylen::lua::graphics2d
