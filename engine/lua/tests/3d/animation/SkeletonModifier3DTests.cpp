#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::animation3d {

// Runs the skeleton modifiers of 3D animators and the kinds of modifiers of scripts from Lua on the headless engine.
class SkeletonModifier3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            animation3d = require('haylen.animation3d')
            nodes3d = require('haylen.nodes3d')
            m = require('haylen.math')
            leg = animation3d.newSkeleton({
                {name = 'Hip', position = {0, 1, 0}},
                {name = 'Knee', parent = 1, position = {0, -0.5, 0}},
                {name = 'Foot', parent = 2, position = {0, -0.5, 0}},
            })
            tree = nodes3d.tree(require('haylen.nodes').newWorld())
            character = tree:add({name = 'Character'})
            animator = animation3d.animator(character:addComponent('animator3d'))
            animator.skeleton = leg
            rounded = function(value) return math.floor(value * 100 + 0.5) / 100 end
            foot = function()
                local at = animator:modelMatrix('Foot'):translation()
                return string.format('%.2f %.2f %.2f', rounded(at.x), rounded(at.y), rounded(at.z))
            end
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

// An animator makes a modifier from the description of a built-in kind, and the modifier reaches its target, follows a node and fades by its weight.
TEST_F(SkeletonModifier3DTest, BendsALegTowardItsTargetByTheWeightOfTheModifier) {
    fixture.runLua("ik = animator:addModifier('leg', {kind = 'twoBone', upper = 'Hip', middle = 'Knee', ['end'] = 'Foot', pole = {0, 0, 1}}, {target = m.vec3(0, 0.3, 0)})");
    fixture.frames(1);
    EXPECT_EQ(lua("return foot()"), "0.00 0.30 0.00");
    EXPECT_EQ(lua("return string.format('%s %s %.1f %s', animator.modifiers[1], tostring(animator:modifier('leg') == ik), animator:modifierWeight('leg'), tostring(ik.moving))"), "leg true 1.0 false");

    fixture.runLua("ball = tree:add({name = 'Ball', position = {0, 0.4, 0.1}}) ik.target = ball");
    fixture.frames(1);
    EXPECT_EQ(lua("return foot() .. ' ' .. tostring(ik.target == ball)"), "0.00 0.40 0.10 true");

    fixture.runLua("animator:fadeModifier('leg', 0, 0.25)");
    fixture.frames(20);
    EXPECT_EQ(lua("return string.format('%.1f ', animator:modifierWeight('leg')) .. foot()"), "0.0 0.00 0.00 0.00");
    EXPECT_EQ(lua("animator:removeModifier('leg') return tostring(#animator.modifiers) .. ' ' .. tostring(animator:modifier('leg'))"), "0 nil");
}

// The feet of an animator stand on the bodies of the physics world of its tree, which a script also casts against through the pose.
TEST_F(SkeletonModifier3DTest, StandsTheFeetOnTheBodiesOfThePhysicsWorld) {
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        place = require('haylen.nodes').newWorld()
        physics = physics3d.world(place)
        physics:addBody({type = 'static', shape = physics3d.newBox({4, 1, 4}), position = {0, -0.3, 0}})
        walker = nodes3d.tree(place):add({name = 'Walker'})
        legs = animation3d.animator(walker:addComponent('animator3d'))
        legs.skeleton = leg
        legs:addModifier('feet', {kind = 'footPlacement', legs = {{upper = 'Hip', middle = 'Knee', ['end'] = 'Foot', pole = {0, 0, 1}}}, smoothing = 0})
        animation3d.addModifierKind('probe', function()
            return {
                apply = function(pose)
                    local hit = pose:castGround(m.ray3d({0, 1, 0}, {0, -1, 0}, 2))
                    probed = hit and string.format('%.2f %.2f', hit.point.y, hit.normal.y) or 'none'
                end,
            }
        end)
        legs:addModifier('probe', {kind = 'probe'})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(lua("local at = legs:modelMatrix('Foot'):translation() return string.format('%.2f %.2f %.2f ', rounded(at.x), rounded(at.y), rounded(at.z)) .. probed"), "0.00 0.20 0.00 0.20 1.00");
}

// A script adds a kind of modifier whose function makes the table of each modifier, whose `apply` moves the pose that it lends for that call alone.
TEST_F(SkeletonModifier3DTest, MovesThePoseThroughTheKindsOfScripts) {
    // clang-format off
    fixture.runLua(R"(
        seen = {}
        kind = animation3d.addModifierKind('plant', function(description)
            return {
                apply = function(pose)
                    kept = pose
                    seen = {pose.boneCount, pose:findBone('Knee'), pose.deltaSeconds > 0}
                    pose:setModelTransform(description.bone, pose.target)
                end,
                moving = function() return true end,
            }
        end)
        plant = animator:addModifier('plant', {kind = 'plant', bone = 'Foot'}, {target = m.vec3(0.2, 0.1, 0)})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(lua("return foot() .. string.format(' %d %d %s %s', seen[1], seen[2], tostring(seen[3]), tostring(plant.moving))"), "0.20 0.10 0.00 3 2 true true");
    EXPECT_NE(lua("return kept.boneCount").find("The pose of a skeleton modifier moves only while its \"apply\" function runs."), std::string::npos);
    EXPECT_NE(lua("for _, name in ipairs(animation3d.modifierKinds()) do if name == 'plant' then return 'found' end end return 'missing'").find("found"), std::string::npos);

    // A kind that ends leaves its modifiers without effect, as every function of a script that ended, so the pose is again what the clips wrote.
    fixture.runLua("kind:disconnect()");
    fixture.frames(1);
    EXPECT_EQ(lua("return foot() .. ' ' .. tostring(plant.moving)"), "0.00 0.00 0.00 false");
    EXPECT_NE(lua("animator:addModifier('again', {kind = 'plant', bone = 'Foot'})").find("names no kind of skeleton modifier."), std::string::npos);
}

TEST_F(SkeletonModifier3DTest, RefusesWhatItCannotTake) {
    EXPECT_NE(lua("animator:addModifier('leg', {kind = 'spring'})").find("names no kind of skeleton modifier. The kinds are"), std::string::npos);
    EXPECT_NE(lua("animator:addModifier('leg', {kind = 'lookAt', bones = {'Neck'}})").find("names the bone \"Neck\", which the skeleton lacks."), std::string::npos);
    EXPECT_NE(lua("animator:addModifier('leg', {kind = 'lookAt', bones = {'Knee'}}, {speed = 2})").find("Unknown option \"speed\"."), std::string::npos);
    EXPECT_NE(lua("animator:addModifier('leg', {kind = 'lookAt', bones = {'Knee'}}, {target = 'up'})").find("The target of a skeleton modifier is a node, a position or a transform in the world, or nil for none."), std::string::npos);
    EXPECT_NE(lua("animation3d.addModifierKind('empty', function() return {} end) animator:addModifier('leg', {kind = 'empty'})").find("needs the function \"apply\"."), std::string::npos);
    EXPECT_EQ(lua("return tostring(#animator.modifiers)"), "0");
}

} // namespace haylen::lua::animation3d
