#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::animation2d {

// Runs the skeleton modifiers of 2D animators through the kinds of modifiers of scripts on the headless engine.
class SkeletonModifier2DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            animation2d = require('haylen.animation2d')
            nodes2d = require('haylen.nodes2d')
            m = require('haylen.math')
            local graphics = require('haylen.graphics')
            local builder = animation2d.newAtlasBuilder()
            builder:add('cape', graphics.newImage(8, 8))
            tail = animation2d.newSkeleton({bones = {
                {name = 'Hip', x = 10, y = -40},
                {name = 'Cape', parent = 'Hip', y = 5, length = 30},
                {name = 'Tip', parent = 'Cape', x = 30},
            }}, builder:build())
            tree = nodes2d.tree(require('haylen.nodes').newWorld())
            hero = tree:add({name = 'Hero', x = 100})
            animator = animation2d.animator(hero:addComponent('animator2d'))
            animator.skeleton = tail
            tip = function()
                local at = animator.pose:bone('Tip')
                return string.format('%.1f %.1f', at.worldX, at.worldY)
            end
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

// A script adds a kind of modifier whose `apply` moves the pose that it lends for that call alone, reads its target in the space of the skeleton and fades by its weight.
TEST_F(SkeletonModifier2DTest, MovesThePoseThroughTheKindsOfScripts) {
    // clang-format off
    fixture.runLua(R"(
        kind = animation2d.addModifierKind('drape', function(description)
            return {
                apply = function(pose)
                    kept = pose
                    seen = string.format('%d %d %.0f %s', pose.boneCount, pose:findBone('Cape'), pose:boneLength('Cape'), tostring(pose.deltaSeconds > 0))
                    local cape = pose:modelTransform(description.bone)
                    pose:rotateModel(description.bone, math.atan(pose.target.y - cape.y, pose.target.x - cape.x) - cape.rotation)
                end,
                moving = function() return true end,
            }
        end)
        drape = animator:addModifier('drape', {kind = 'drape', bone = 'Cape'}, {target = m.vec2(110, 300)})
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(lua("return tip() .. ' ' .. seen .. ' ' .. tostring(drape.moving)"), "10.0 -5.0 3 2 30 true true");
    EXPECT_EQ(lua("return animator.modifiers[1] .. ' ' .. tostring(animator:modifier('drape') == drape) .. ' ' .. drape.target.y"), "drape true 300.0");
    EXPECT_NE(lua("return kept.boneCount").find("The pose of a skeleton modifier moves only while its \"apply\" function runs."), std::string::npos);

    // The target follows a node, here one to the left of the character.
    fixture.runLua("ball = tree:add({name = 'Ball', x = 0, y = -35}) drape.target = ball");
    fixture.frames(1);
    EXPECT_EQ(lua("return tip() .. ' ' .. tostring(drape.target == ball)"), "-20.0 -35.0 true");

    fixture.runLua("animator:fadeModifier('drape', 0)");
    fixture.frames(1);
    EXPECT_EQ(lua("return tip() .. ' ' .. animator:modifierWeight('drape')"), "40.0 -35.0 0.0");

    // A kind that ends leaves its modifiers without effect.
    fixture.runLua("animator:fadeModifier('drape', 1) kind:disconnect()");
    fixture.frames(1);
    EXPECT_EQ(lua("return tip() .. ' ' .. tostring(drape.moving)"), "40.0 -35.0 false");
    EXPECT_EQ(lua("animator:removeModifier('drape') return tostring(#animator.modifiers) .. ' ' .. tostring(animator:modifier('drape'))"), "0 nil");
}

TEST_F(SkeletonModifier2DTest, RefusesWhatItCannotTake) {
    EXPECT_NE(lua("animator:addModifier('cape', {kind = 'spring'})").find("names no kind of skeleton modifier. The app and its plugins added none."), std::string::npos);
    fixture.runLua("animation2d.addModifierKind('still', function() return {apply = function(pose) pose:setTransform('Cape', {turn = 1}) end} end)");
    EXPECT_NE(lua("animator:addModifier('cape', {kind = 'still'}, {speed = 2})").find("Unknown option \"speed\"."), std::string::npos);
    EXPECT_NE(lua("animator:addModifier('cape', {kind = 'still'}, {target = 'up'})").find("The target of a skeleton modifier is a node, a position or a table"), std::string::npos);
    EXPECT_NE(lua("animation2d.addModifierKind('empty', function() return {} end) animator:addModifier('cape', {kind = 'empty'})").find("needs the function \"apply\"."), std::string::npos);
    EXPECT_EQ(lua("return table.concat(animation2d.modifierKinds(), ' ') .. ' ' .. #animator.modifiers"), "empty still 0");
}

} // namespace haylen::lua::animation2d
