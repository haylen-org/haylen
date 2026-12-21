#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::animation3d {

// Runs the `boneAttachment3d` component of 3D nodes from Lua on the headless engine, on a character whose hand reaches from one meter to two meters along x in a second.
class BoneAttachment3DLuaTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            animation3d = require('haylen.animation3d')
            m = require('haylen.math')
            nodes3d = require('haylen.nodes3d')
            reach = animation3d.newClip({
                name = 'reach',
                tracks = {animation3d.newTrack({target = 'Hand', property = 'position', type = 'vec3', times = {0, 1}, values = {1, 0, 0, 2, 0, 0}})},
            })
            nodesWorld = require('haylen.nodes').newWorld()
            tree = nodes3d.tree(nodesWorld)
            character = tree:add({name = 'Character', position = m.vec3(10, 0, 0), children = {{name = 'Sword'}}})
            animator = animation3d.animator(character:addComponent('animator3d', {clip = 'reach'}))
            animator.skeleton = animation3d.newSkeleton({{name = 'Root'}, {name = 'Hand', parent = 1}})
            animator:addClip(reach)
            attachment = character:find('Sword'):addComponent('boneAttachment3d', {bone = 'Hand', offsetPosition = m.vec3(0, 0.5, 0)})
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

// The node of an attachment follows its bone with its offset, and a clone of the character follows its own pose.
TEST_F(BoneAttachment3DLuaTest, FollowsTheBoneOfItsAnimator) {
    fixture.frames(15);
    fixture.runLua("copy = character:clone() copy.x = -10 animation3d.animator(copy:component('animator3d')).paused = true");
    fixture.frames(15);
    EXPECT_EQ(lua("local p = character:find('Sword').worldPosition local q = copy:find('Sword').worldPosition return string.format('%.2f %.2f %.2f %.2f', p.x, p.y, q.x, q.y)"), "11.50 0.50 -8.75 0.50");
    EXPECT_EQ(lua("return attachment:get('bone') .. ' ' .. tostring(attachment:get('offsetPosition')) .. ' ' .. tostring(attachment:get('offsetRotation'):approximately(m.quat()))"), "Hand Vec3(0.0, 0.5, 0.0) true");
}

// An attachment refuses properties it lacks and values of the wrong kind, and an animator handle refuses its component.
TEST_F(BoneAttachment3DLuaTest, RefusesWrongProperties) {
    EXPECT_NE(lua("attachment:set('length', 2)").find("The \"boneAttachment3d\" component has no property \"length\"."), std::string::npos);
    EXPECT_NE(lua("attachment:set('bone', 3)").find("bone"), std::string::npos);
    EXPECT_NE(lua("animation3d.animator(attachment)").find("An animator handle needs an \"animator3d\" component."), std::string::npos);
}

} // namespace haylen::lua::animation3d
