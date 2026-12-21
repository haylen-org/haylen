#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

class Articulation3DTest : public ::testing::Test {
  protected:
    test::LuaFixture fixture;
};

TEST_F(Articulation3DTest, SwingsATreeOfLinksWhoseJointsStayClosed) {
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        m = require('haylen.math')
        place = nodes.newWorld()
        world = physics3d.world(place)
        links = {}
        for index = 1, 6 do
            local top = 5 - 0.5 * (index - 1)
            links[index] = {parent = index > 1 and index - 1 or nil, joint = 'spherical', shape = physics3d.newBox({0.1, 0.5, 0.1}), position = {0, top - 0.25, 0}, mass = 0.5, point = {0, top, 0}}
        end
        links[7] = {parent = 6, joint = 'revolute', shape = physics3d.newSphere(0.2), position = {0, 1.8, 0}, mass = 10, point = {0, 2, 0}, axis = {0, 0, 1}, lower = -0.5, upper = 0.5}
        arm = world:addArticulation({links = links, substeps = 4})
        arm:setJointRotation(1, m.fromAxisAngle({0, 0, 1}, 0.5))
        for step = 1, 60 do
            arm:applyForce(7, {200, 0, 0})
            world:step(1 / 60)
        end
        load = arm:link(7)
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return string.format('%d %s %s %s', arm.linkCount, arm:jointType(1), arm:jointType(7), load.type)"), "7 spherical revolute kinematic");
    EXPECT_EQ(fixture.lua("return tostring(load.position.x > 0.5)"), "true");
    EXPECT_EQ(fixture.lua("local angle = arm:jointPosition(7) return tostring(angle >= -0.52 and angle <= 0.52)"), "true");
    EXPECT_EQ(fixture.lua("arm:setJointPosition(7, 0.25) return string.format('%.2f', arm:jointPosition(7))"), "0.25");
    EXPECT_EQ(fixture.lua("arm:setJointRotation(2, m.fromAxisAngle({1, 0, 0}, 0.3)) arm:setJointAngularVelocity(2, {0, 0, 2}) local rotation, spin = arm:jointRotation(2), arm:jointAngularVelocity(2) return string.format('%.2f %.2f %.2f', rotation.x, rotation.w, spin.z)"), "0.15 0.99 2.00");
}

TEST_F(Articulation3DTest, HangsFromABodyFallsAsleepAndPlacesItsFreeRoot) {
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        world:addBody({type = 'static', shape = physics3d.newBox({20, 1, 20}), position = {0, -0.5, 0}})
        crate = world:addBody({shape = physics3d.newBox({1, 1, 1}), position = {0, 0.5, 0}, mass = 50})
        arm = world:addArticulation({parent = crate, links = {{joint = 'revolute', shape = physics3d.newBox({1, 0.1, 0.1}), position = {1, 1.2, 0}, mass = 2, point = {0.5, 1.2, 0}, axis = {0, 1, 0}, damping = 5, stiffness = 50}}})
        slab = world:addArticulation({sleepEnabled = false, links = {{joint = 'free', shape = physics3d.newBox({1.2, 0.2, 0.8}), position = {5, 0.4, 0}, mass = 20}}})
        for step = 1, 180 do
            world:step(1 / 60)
        end
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return string.format('%s %s', tostring(arm.awake), tostring(slab.awake))"), "false true");
    EXPECT_EQ(fixture.lua("arm:applyTorque(1, {0, 10, 0}, {wake = false}) world:step(1 / 60) return tostring(arm.awake)"), "false");
    EXPECT_EQ(fixture.lua("arm:setJointTarget(1, 0.5) return tostring(arm.awake)"), "true");
    EXPECT_EQ(fixture.lua("slab:setRootTransform({2, 3, 0}, {0, 0, 0, 1}) slab.rootLinearVelocity = {1, 0, 0} return string.format('%.2f %.2f %.2f', slab.rootPosition.x, slab.rootPosition.y, slab.rootLinearVelocity.x)"), "2.00 3.00 1.00");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() arm.rootPosition = {0, 0, 0} end) return message:match('Only the free root.*')"), "Only the free root of a 3D articulation moves where the app places it. A root of another joint follows the world or its parent.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addArticulation, world, {parent = crate, links = {{joint = 'free', shape = physics3d.newSphere(0.2)}}}) return message:match('The root.*')"), "The root of a 3D articulation that hangs from a \"parent\" needs a joint to it, such as \"fixed\", \"revolute\" or \"spherical\", instead of \"free\".");
}

TEST_F(Articulation3DTest, SinksTheBoatItRidesAndSwingsOnPlatformsAndWalls) {
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        boat = world:addBody({shape = physics3d.newBox({4, 1, 2}), mass = 100, linearDamping = 0, angularDamping = 0})
        crane = world:addArticulation({parent = boat, links = {{joint = 'fixed', shape = physics3d.newBox({0.2, 2, 0.2}), position = {0, 1.5, 0}, mass = 25, point = {0, 0.5, 0}}}})
        platform = world:addBody({type = 'kinematic', shape = physics3d.newBox({1, 0.2, 1}), position = {10, 5, 0}})
        pendulum = world:addArticulation({parent = platform, links = {{joint = 'revolute', shape = physics3d.newBox({0.1, 1, 0.1}), position = {10, 4.4, 0}, mass = 1, point = {10, 4.9, 0}, axis = {0, 0, 1}}}})
        wall = world:addBody({type = 'static', shape = physics3d.newBox({1, 1, 1}), position = {-10, 2, 0}})
        arm = world:addArticulation({parent = wall, links = {{joint = 'revolute', shape = physics3d.newBox({1, 0.1, 0.1}), position = {-9, 2, 0}, mass = 2, point = {-9.5, 2, 0}, axis = {0, 0, 1}}}})
        platform.linearVelocity = {2, 0, 0}
        world:step(1 / 60)
        kick = pendulum:jointVelocity(1)
        for step = 1, 600 do
            boat:applyBuoyancy({surface = {0, 0, 0}, buoyancy = 2, linearDrag = 2, angularDrag = 1}, 1 / 60)
            world:step(1 / 60)
        end
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return tostring(math.abs(kick + 3) < 0.3)"), "true");
    EXPECT_EQ(fixture.lua("return tostring(math.abs(boat.position.y + 0.125) < 0.02)"), "true");
    EXPECT_EQ(fixture.lua("return tostring(arm:jointPosition(1) < -0.1)"), "true");
    EXPECT_EQ(fixture.lua("return string.format('%.2f %.2f', wall.position.x, platform.position.x)"), "-10.00 30.03");
}

TEST_F(Articulation3DTest, RaisesOnBadOptionsWrongJointsAndOnceItIsGone) {
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        arm = world:addArticulation({links = {{joint = 'revolute', shape = physics3d.newBox({1, 0.1, 0.1}), position = {0.5, 0, 0}, axis = {0, 0, 1}, stiffness = 20}}})
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("local ok, message = pcall(arm.jointRotation, arm, 1) return message:match('Only a spherical.*')"), "Only a spherical joint of a 3D articulation has a rotation and an angular velocity of its own.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addArticulation, world, {links = {}}) return message:match('A 3D articulation.*')"), "A 3D articulation needs the option \"links\", the links of its tree from the root down.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addArticulation, world, {links = {{shape = physics3d.newSphere(1), parent = 0}}}) return message:match('The \"parent\".*')"), "The \"parent\" of a link of a 3D articulation is the number of a link listed before it, counting from one.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addArticulation, world, {bones = {}}) return message:match('Unknown.*')"), "Unknown option \"bones\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(arm.link, arm, 2) return message:match('the link.*')"), "the link is outside the articulation)");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(arm:link(1).destroy, arm:link(1)) return message:match('The link.*')"), "The link of a 3D articulation belongs to the articulation. Change it through the articulation.");
    EXPECT_EQ(fixture.lua("arm:destroy() local ok, message = pcall(function() return arm.linkCount end) return string.format('%s %s %d', tostring(arm.valid), message:match('The 3D articulation.*'), world.bodyCount)"), "false The 3D articulation was destroyed. 0");
}

} // namespace haylen::lua::physics3d
