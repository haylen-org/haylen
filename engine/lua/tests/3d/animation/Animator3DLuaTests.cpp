#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::animation3d {

// Runs the `animator` component of 3D nodes and its `Animator3D` handle from Lua on the headless engine.
class Animator3DLuaTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            animation3d = require('haylen.animation3d')
            nodes3d = require('haylen.nodes3d')
            walk = animation3d.newClip({
                name = 'walk',
                tracks = {
                    animation3d.newTrack({target = 'Hips', property = 'position', type = 'vec3', times = {0, 1}, values = {0, 0, 0, 0, 1, 0}}),
                    animation3d.newTrack({target = 'Hand', property = 'position', type = 'vec3', times = {0, 1}, values = {1, 0, 0, 2, 0, 0}}),
                    animation3d.newTrack({target = 'Hips', property = 'mood', type = 'string', interpolation = 'step', times = {0, 0.5}, strings = {'calm', 'happy'}}),
                },
                events = {{time = 0.25, name = 'step'}},
            })
            arm = animation3d.newSkeleton({{name = 'Root'}, {name = 'Hand', parent = 1}})
            tree = nodes3d.newTree()
            character = tree:add({name = 'Character', children = {{name = 'Hips'}}})
            component = character:addComponent('animator', {clip = 'walk', loop = 'once'})
            animator = animation3d.animator(component)
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

// An animator waits for the clip it names, plays it on the nodes of its subtree and on the bones of its skeleton, and reads the values of its other tracks.
TEST_F(Animator3DLuaTest, PlaysItsClipOnNodesAndBones) {
    EXPECT_EQ(lua("return tostring(animator.playing) .. ' ' .. animator.clip .. ' ' .. tostring(animator:value('Hips', 'mood'))"), "false walk nil");
    fixture.runLua("animator.skeleton = arm animator:addClip(walk)");
    fixture.frames(30);
    EXPECT_EQ(lua("return string.format('%.2f %.2f %s %s %d', character:find('Hips').y, animator:modelMatrix('Hand'):translation().x, animator:value('Hips', 'mood'), animator.loop, #animator.clips)"), "0.50 1.50 happy once 1");
    EXPECT_EQ(lua("return component:get('clip') .. ' ' .. string.format('%.2f', component:get('time')) .. ' ' .. tostring(animator.skeleton == arm)"), "walk 0.50 true");

    fixture.runLua("animator.paused = true component:set('speed', 2)");
    fixture.frames(5);
    EXPECT_EQ(lua("return string.format('%.2f %.1f', animator.time, animator.speed)"), "0.50 2.0");
    EXPECT_EQ(lua("animator:removeClip('walk') return tostring(animator.playing) .. ' ' .. animator.clip"), "false walk");
    EXPECT_EQ(lua("animator.clip = nil return tostring(animator.clip)"), "nil");
}

// The events of an animator reach listeners with owners once the update of every animator of the frame ends.
TEST_F(Animator3DLuaTest, ReportsEventsToOwnedListeners) {
    // clang-format off
    fixture.runLua(R"(
        heard = {}
        owner = {}
        animator:on('event', function(event) heard[#heard + 1] = event.name .. ':' .. tostring(character:find('Hips').y >= 0.25) end, {owner = owner})
        animator:on('complete', function() heard[#heard + 1] = 'complete' end, {owner = owner})
        animator:addClip(walk)
    )");
    // clang-format on
    fixture.frames(70);
    EXPECT_EQ(lua("return table.concat(heard, ' ') .. ' ' .. tostring(animator.finished)"), "step:true complete true");

    fixture.runLua("heard = {} owner = nil collectgarbage() collectgarbage() animator.time = 0");
    fixture.frames(30);
    EXPECT_EQ(lua("return #heard"), "0");
    EXPECT_NE(lua("animator:on('loop', function() end)").find("Unknown animator event \"loop\". Animators report \"event\" and \"complete\"."), std::string::npos);
}

// A clone of the node holds an animator with the same clips at the same time, and a handle of a removed animator refuses every member but `valid`.
TEST_F(Animator3DLuaTest, ClonesAndRefuses) {
    fixture.runLua("animator:addClip(walk)");
    fixture.frames(15);
    EXPECT_EQ(lua("local copy = animation3d.animator(character:clone():component('animator')) return string.format('%.2f %d %s', copy.time, #copy.clips, tostring(copy == animator))"), "0.25 1 false");

    EXPECT_NE(lua("animator.clip = 'run'").find("holds no clip named \"run\". Add the clip to the animator first."), std::string::npos);
    EXPECT_NE(lua("animator:addClip(walk)").find("holds a clip named \"walk\" already."), std::string::npos);
    EXPECT_NE(lua("animator:modelMatrix('Hand')").find("The animator has no skeleton, so it has no pose."), std::string::npos);
    EXPECT_NE(lua("character:find('Hips'):addComponent('animator', {volume = 1})").find("The \"animator\" component has no property \"volume\"."), std::string::npos);
    EXPECT_NE(lua("component:set('loop', 'twice')").find("The property \"loop\" of \"AnimatorComponent3D\" has no value named \"twice\"."), std::string::npos);
    EXPECT_EQ(lua("component:remove() return tostring(animator.valid)"), "false");
    EXPECT_NE(lua("return animator.time").find("holds no \"animator\" component."), std::string::npos);
}

} // namespace haylen::lua::animation3d
