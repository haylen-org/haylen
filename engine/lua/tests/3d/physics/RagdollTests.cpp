#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

class Ragdoll3DTest : public ::testing::Test {
  protected:
    // A world with a floor and a small figure of four parts on the bones of a skeleton, with a pose of that skeleton.
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            physics3d = require('haylen.physics3d')
            animation3d = require('haylen.animation3d')
            m = require('haylen.math')
            nodes = require('haylen.nodes')
            skeleton = animation3d.newSkeleton({
                {name = 'hips', position = {0, 1, 0}},
                {name = 'spine', parent = 1, position = {0, 0.3, 0}},
                {name = 'head', parent = 2, position = {0, 0.4, 0}},
                {name = 'arm', parent = 2, position = {0.2, 0.3, 0}, rotation = m.fromAxisAngle({0, 0, 1}, -1.5707964)},
            })
            pose = animation3d.newPose(skeleton)
            block = physics3d.newBox({0.3, 0.25, 0.2})
            parts = {
                {bone = 'hips', shape = block, position = {0, 0.1, 0}},
                {bone = 'spine', shape = block, position = {0, 0.15, 0}, swingLimit = 0.8},
                {bone = 'head', shape = physics3d.newSphere(0.12), position = {0, 0.12, 0}},
                {bone = 'arm', shape = physics3d.newCapsule(0.3, 0.08), position = {0, 0.17, 0}, swingLimit = 1.2},
            }
        )");
        // clang-format on
    }

    test::LuaFixture fixture;
};

TEST_F(Ragdoll3DTest, FallsLimpAndHandsOutItsBodiesAndJoints) {
    // clang-format off
    fixture.runLua(R"(
        place = nodes.newWorld()
        world = physics3d.world(place)
        world:addBody({type = 'static', shape = physics3d.newBox({40, 1, 40}), position = {0, -0.5, 0}})
        ragdoll = world:addRagdoll({skeleton = skeleton, parts = parts, position = {0, 1, 0}})
        for step = 1, 240 do world:step(1 / 60) end
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return string.format('%d %d %s %s', ragdoll.partCount, ragdoll:findPart('arm'), tostring(ragdoll:findPart('nose')), tostring(ragdoll:joint(1)))"), "4 4 nil nil");
    EXPECT_EQ(fixture.lua("return string.format('%s %s %s', ragdoll:joint(4).type, tostring(ragdoll:joint(4).first == ragdoll:body(2)), tostring(ragdoll:body(3).y < 0.8))"), "swingTwist true true");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(ragdoll.body, ragdoll, 5) return message:match('the part.*')"), "the part is outside the ragdoll)");
}

TEST_F(Ragdoll3DTest, FollowsAPoseWithItsMotorsAndReadsItBack) {
    // clang-format off
    fixture.runLua(R"(
        place = nodes.newWorld()
        world = physics3d.world(place, {gravity = {0, 0, 0}})
        ragdoll = world:addRagdoll({skeleton = skeleton, parts = parts})
        pose:setTransform('spine', m.transform3d({0, 0.3, 0}, m.fromAxisAngle({0, 0, 1}, 0.6)))
        ragdoll:driveToPose(pose)
        ragdoll.motorStrength = 1
        for step = 1, 180 do world:step(1 / 60) end
        read = animation3d.newPose(skeleton)
        position, rotation = ragdoll:readPose(read)
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return tostring(read:transform('spine').rotation:angleTo(m.fromAxisAngle({0, 0, 1}, 0.6)) < 0.05)"), "true");
    EXPECT_EQ(fixture.lua("return string.format('%.1f %s', ragdoll.motorStrength, ragdoll:joint(2).motor.state)"), "1.0 position");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() ragdoll.motorStrength = 2 end) return message:match('The motor.*')"), "The motor strength of a 3D ragdoll goes from 0, limp, to 1, which drives at its max motor torque.");
}

TEST_F(Ragdoll3DTest, MovesAlongAnAnimationAndFallsOnFromIt) {
    // clang-format off
    fixture.runLua(R"(
        place = nodes.newWorld()
        world = physics3d.world(place, {gravity = {0, 0, 0}})
        ragdoll = world:addRagdoll({skeleton = skeleton, parts = parts})
        ragdoll.kinematic = true
        for step = 1, 30 do
            ragdoll:moveToPose(pose, 1 / 60, {position = {step / 30, 0, 0}})
            world:step(1 / 60)
        end
        ragdoll.kinematic = false
        world:step(1 / 60)
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return string.format('%.1f %s', ragdoll:body(1).linearVelocity.x, ragdoll:body(1).type)"), "2.0 dynamic");
}

TEST_F(Ragdoll3DTest, RaisesOnBadPartsAndOnceItIsGone) {
    // clang-format off
    fixture.runLua(R"(
        place = nodes.newWorld()
        world = physics3d.world(place)
        ragdoll = world:addRagdoll({skeleton = skeleton, parts = parts})
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addRagdoll, world, {skeleton = skeleton, parts = {{bone = 'tail', shape = block}}}) return message:match('A part.*')"), "A part of a 3D ragdoll names the bone \"tail\", which its skeleton lacks.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addRagdoll, world, {skeleton = skeleton, parts = parts, stiff = true}) return message:match('Unknown.*')"), "Unknown option \"stiff\".");
    EXPECT_EQ(fixture.lua("local count = world:stats().bodies ragdoll:destroy() return string.format('%d %d %s', count, world:stats().bodies, tostring(ragdoll.valid))"), "4 0 false");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() return ragdoll.partCount end) return message:match('The 3D ragdoll.*')"), "The 3D ragdoll was destroyed.");
}

// The modifier of a ragdoll joins it to an animator: a kinematic ragdoll follows the animation, and the animator shows where the bodies of a dynamic one stand by the weight of the modifier.
TEST_F(Ragdoll3DTest, JoinsAnAnimatorThroughItsModifier) {
    // clang-format off
    fixture.runLua(R"(
        place = require('haylen.nodes').newWorld()
        world = physics3d.world(place, {gravity = {0, 0, 0}})
        ragdoll = world:addRagdoll({skeleton = skeleton, parts = parts})
        ragdoll.kinematic = true
        figure = require('haylen.nodes3d').tree(place):add({name = 'Figure'})
        figure.position = m.vec3(1, 0, 0)
        animator = animation3d.animator(figure:addComponent('animator3d'))
        animator.skeleton = skeleton
        joined = animator:addModifier('ragdoll', ragdoll.modifier)
        function hips()
            local at = animator:modelMatrix('hips'):translation()
            return string.format('%.2f %.2f %.2f', at.x, at.y, at.z)
        end
    )");
    // clang-format on
    fixture.frames(1);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("local at = ragdoll:body(1).position return string.format('%.2f %.2f %.2f %s ', at.x, at.y, at.z, tostring(joined == ragdoll.modifier)) .. hips()"), "1.00 1.10 0.00 true 0.00 1.00 0.00");

    fixture.runLua("ragdoll.kinematic = false ragdoll:body(1).position = m.vec3(1, 0.6, 0.3)");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return hips()"), "0.00 0.50 0.30");

    fixture.runLua("animator:fadeModifier('ragdoll', 0)");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return hips()"), "0.00 1.00 0.00");
    EXPECT_EQ(fixture.lua("ragdoll:destroy() animator:fadeModifier('ragdoll', 1) return tostring(ragdoll.valid)"), "false");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return hips()"), "0.00 1.00 0.00");
}

} // namespace haylen::lua::physics3d
