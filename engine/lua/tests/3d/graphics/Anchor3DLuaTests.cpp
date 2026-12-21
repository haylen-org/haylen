#include <gtest/gtest.h>

#include <string>

#include "support/LuaUiFixture.hpp"

namespace haylen::lua::graphics3d {

// Anchors GUIs of `haylen.ui` to points of a 3D world from Lua on the headless engine, through a camera at 5 meters on the z axis that looks at the origin.
class Anchor3DLuaTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    void SetUp() override {
        getFixture().runLua("m = require('haylen.math') ui = require('haylen.ui') graphics3d = require('haylen.graphics3d') camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)})");
    }

    std::string lua(const std::string& source) {
        return getFixture().lua(source);
    }
};

TEST_F(Anchor3DLuaTest, CreatesAnchorsWhoseOptionsAreTheirProperties) {
    getFixture().runLua("anchor = graphics3d.newAnchor(camera, m.vec3(0, 0, 0), {offset = m.vec3(0, 1, 0), occlusion = 'fade', clampToScreen = true, scaleDistance = 4})");
    EXPECT_EQ(lua("return string.format('%s %s %s %.1f %.1f %.1f %.2f %.1f', anchor.occlusion, tostring(anchor.clampToScreen), tostring(anchor.arrow), anchor.offset.y, anchor.pivot.y, anchor.scaleDistance, anchor.minScale, anchor.visibility)"), "fade true true 1.0 1.0 4.0 0.25 1.0");
    EXPECT_EQ(lua("return tostring(rawequal(anchor.camera, camera))"), "true");

    // A point target reads back as its point, and a node takes its place.
    EXPECT_EQ(lua("anchor.target = m.vec3(2, 0, 0) return anchor.target.x"), "2.0");
    EXPECT_EQ(lua("local nodes3d = require('haylen.nodes3d') local world = require('haylen.nodes').newWorld() local tree = nodes3d.tree(world) local node = tree:add({name = 'hero'}) anchor.target = node return anchor.target.name"), "hero");
    EXPECT_EQ(lua("anchor.occlusion = 'hide' anchor.fadeTime = 0.5 return anchor.occlusion .. ' ' .. anchor.fadeTime"), "hide 0.5");
}

// A leader is `true` for the style of the theme or a table of its color and width, reads back as that table and goes away with `false`.
TEST_F(Anchor3DLuaTest, TakesALeaderAsAnOptionAndAProperty) {
    getFixture().runLua("anchor = graphics3d.newAnchor(camera, m.vec3(0, 0, 0), {offset = m.vec3(0, 1, 0), leader = true})");
    EXPECT_EQ(lua("return string.format('%s %.1f', tostring(anchor.leader.color), anchor.leader.width)"), "nil 1.5");
    EXPECT_EQ(lua("anchor.leader = {color = m.color(1, 0.5, 0, 1), width = 3} return string.format('%.1f %.1f', anchor.leader.color.g, anchor.leader.width)"), "0.5 3.0");
    EXPECT_EQ(lua("anchor.leader = false return tostring(anchor.leader)"), "nil");
    EXPECT_NE(lua("anchor.leader = {width = 0}").find("The width of the leader of a 3D anchor must be a finite number above 0."), std::string::npos);
    EXPECT_NE(lua("anchor.leader = {thickness = 2}").find("Unknown option \"thickness\"."), std::string::npos);
    EXPECT_NE(lua("anchor.leader = 2").find("leader"), std::string::npos);
}

TEST_F(Anchor3DLuaTest, RefusesTargetsAndOptionsItCannotUse) {
    EXPECT_NE(lua("graphics3d.newAnchor(camera, m.vec3(0, 0, 0), {colour = 1})").find("Unknown option \"colour\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newAnchor(camera, m.vec3(0, 0, 0), {occlusion = 'blur'})").find("blur"), std::string::npos);
    EXPECT_NE(lua("graphics3d.newAnchor(camera, 'hero')").find("Vec3, Node3D or MeshInstance3D expected"), std::string::npos);
    EXPECT_NE(lua("graphics3d.newAnchor(m.vec3(0, 0, 0), m.vec3(0, 0, 0))").find("haylen.Camera3D"), std::string::npos);
    EXPECT_NE(lua("graphics3d.newAnchor(camera, m.vec3(0, 0, 0)).minScale = 0").find("The minimum and maximum scales of a 3D anchor must be finite numbers above 0"), std::string::npos);
}

// A GUI anchored to the origin puts the middle of its bottom edge where the camera sees the origin, the middle of the display, keeps the anchor, and lays out in its placement again without it.
TEST_F(Anchor3DLuaTest, AnchorsAGuiOverThePointThatTheCameraSees) {
    // clang-format off
    getFixture().runLua(R"(
        anchor = graphics3d.newAnchor(camera, m.vec3(0, 0, 0))
        gui = ui.mount(ui.button{id = 'tag', text = 'Tag', width = 100, height = 40}, {placement = 'screen'})
        gui:anchorTo(anchor)
    )");
    // clang-format on
    frames(2);
    EXPECT_EQ(lua("local b = gui:bounds('tag') return string.format('%.0f %.0f', b.x + b.width / 2, b.y + b.height)"), "960 540");
    EXPECT_EQ(lua("return tostring(rawequal(gui.anchor, anchor))"), "true");

    getFixture().runLua("gui:anchorTo(nil)");
    frames(2);
    EXPECT_EQ(lua("return tostring(gui.anchor)"), "nil");
    EXPECT_NE(lua("local b = gui:bounds('tag') return string.format('%.0f %.0f', b.x + b.width / 2, b.y + b.height)"), "960 540");
    EXPECT_NE(lua("gui:anchorTo({})").find("GUI anchor expected"), std::string::npos);
    EXPECT_EQ(getFixture().engine().getError(), nullptr);
}

// A GUI anchored to a point behind the camera keeps to the bottom edge of the screen when its anchor asks for it, the way the camera would turn to see the point.
TEST_F(Anchor3DLuaTest, KeepsAGuiWhosePointLeftTheViewOnTheScreen) {
    // clang-format off
    getFixture().runLua(R"(
        anchor = graphics3d.newAnchor(camera, m.vec3(0, 0, 10), {clampToScreen = true})
        gui = ui.mount(ui.button{id = 'marker', text = 'Goal', width = 100, height = 40}, {placement = 'screen'})
        gui:anchorTo(anchor)
    )");
    // clang-format on
    frames(2);
    EXPECT_EQ(lua("local b = gui:bounds('marker') return tostring(b ~= nil and b.y + b.height <= 1080 and b.y + b.height > 900)"), "true");
}

} // namespace haylen::lua::graphics3d
