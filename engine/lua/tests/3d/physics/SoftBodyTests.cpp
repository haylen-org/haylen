#include <gtest/gtest.h>

#include <string>

#include "support/GiveUpCheck.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

TEST(SoftBody3DTest, HangsAClothAndReadsItsVerticesInOneCall) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        collections = require('haylen.collections')
        m = require('haylen.math')
        place = nodes.newWorld()
        world = physics3d.world(place)
        shape = physics3d.newCloth({columns = 5, rows = 5, pin = 'topEdge', mass = 0.5})
        cloth = world:addSoftBody({shape = shape, position = {0, 2, 0}, rotation = m.fromAxisAngle({1, 0, 0}, math.pi / 2), linearDamping = 1})
        for step = 1, 300 do world:step(1 / 60) end
        positions = collections.newFloatBuffer(cloth.vertexCount * 3)
        cloth:readPositions(positions)
        normals = collections.newFloatBuffer(cloth.vertexCount * 3)
        cloth:readNormals(normals)
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return string.format('%d %d %d %d', shape.vertexCount, #shape:faces(), #shape:pinned(), world:stats().softBodies)"), "25 96 5 1");
    EXPECT_EQ(fixture.lua("return string.format('%.2f %.2f %s', positions[2], positions[3], tostring(cloth:isPinned(1)))"), "2.00 0.50 true");
    EXPECT_EQ(fixture.lua("return tostring(positions[24 * 3 + 2] < 1.2 and positions[24 * 3 + 2] > 0.95)"), "true");
    EXPECT_EQ(fixture.lua("return tostring(math.abs(normals[1] ^ 2 + normals[2] ^ 2 + normals[3] ^ 2 - 1) < 1e-4)"), "true");
    EXPECT_EQ(fixture.lua("return tostring(world:raycast(m.ray3d({0, 3, 0.2}, {0, -1, 0}, 10)))"), "nil");

    // Velocities written in one call move every vertex but the pinned ones.
    // clang-format off
    fixture.runLua(R"(
        pushes = collections.newFloatBuffer(cloth.vertexCount * 3)
        for vertex = 1, cloth.vertexCount do pushes:set(vertex * 3 - 2, {0, 0, 3}) end
        cloth:writeVelocities(pushes)
        velocities = collections.newFloatBuffer(cloth.vertexCount * 3)
        cloth:readVelocities(velocities)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return string.format('%.1f %.1f %s', velocities[3], velocities[24 * 3 + 3], tostring(cloth.awake))"), "0.0 3.0 true");
}

TEST(SoftBody3DTest, MakesBoxesBalloonsRopesAndMeshesFromTables) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        world:addBody({type = 'static', shape = physics3d.newBox({20, 1, 20}), position = {0, -0.5, 0}})
        box = world:addSoftBody({shape = physics3d.newSoftBox({size = {1, 1, 1}, resolution = 3}), position = {0, 2, 0}, friction = 0.5})
        balloon = world:addSoftBody({shape = physics3d.newSoftSphere({radius = 0.5, rings = 6, segments = 12, stretchCompliance = 0.001}), position = {3, 2, 0}, pressure = 1000})
        rope = physics3d.newRope({start = {0, 0, 0}, ['end'] = {0, -1, 0}, segments = 4, pinEnd = true})
        mesh = physics3d.newSoftBodyShape({vertices = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, faces = {1, 3, 2, 1, 2, 4, 1, 4, 3, 2, 3, 4}, tetrahedra = {1, 2, 3, 4}, pinned = {1}})
        for step = 1, 120 do world:step(1 / 60) end
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return string.format('%.1f %s %s', box.friction, tostring(box.bounds.min.y > -0.05), tostring(balloon.volume > 0.3))"), "0.5 true true");
    EXPECT_EQ(fixture.lua("return string.format('%d %s %d %d', rope.vertexCount, table.concat(rope:pinned(), ','), mesh.vertexCount, #mesh:faces())"), "5 1,5 4 12");
    EXPECT_EQ(fixture.lua("local near = world:querySoftBodies(require('haylen.math').box3d({-1, -1, -1}, {1, 4, 1})) return #near .. ' ' .. tostring(near[1] == box) .. ' ' .. string.format('%.4f', world.lastStep)"), "1 true 0.0167");
    EXPECT_NE(fixture.lua("world:querySoftBodies(require('haylen.math').box3d({0, 0, 0}, {1, 1, 1}), {sensors = true})").find("Unknown option \"sensors\"."), std::string::npos);
    EXPECT_EQ(fixture.lua("box.pressure = 5 box.iterations = 8 return string.format('%.0f %d %s', box.pressure, box.iterations, tostring(box.awake))"), "5 8 true");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics3d.newCloth, {columns = 4, sails = true}) return message:match('Unknown.*')"), "Unknown option \"sails\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics3d.newSoftBodyShape, {vertices = {{0, 0, 0}, {1, 0, 0}}, faces = {1, 2}}) return message:match('The faces.*')"), "The faces of a 3D soft body take three vertices each.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics3d.newCloth, {pin = 'bottom'}) return tostring(ok)"), "false");
}

TEST(SoftBody3DTest, AttachesMovesAndBlowsItsVertices) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        collections = require('haylen.collections')
        place = nodes.newWorld()
        world = physics3d.world(place)
        hook = world:addBody({type = 'kinematic', shape = physics3d.newBox({0.2, 0.2, 0.2}), position = {0, 2.1, 0}, linearVelocity = {1, 0, 0}})
        rope = world:addSoftBody({shape = physics3d.newRope({start = {0, 2, 0}, ['end'] = {0, 0, 0}, segments = 8, pinStart = false})})
        rope:attach(1, hook)
        flag = world:addSoftBody({shape = physics3d.newCloth({columns = 6, rows = 6, pin = 'topEdge'}), position = {10, 2, 0}})
        wind = world:addForceField({kind = 'wind', position = {10, 2, 0}, size = {4, 4, 4}, strength = 8, direction = {0, 0, 1}, airDrag = 2})
        corner = world:addSoftBody({shape = physics3d.newCloth({columns = 3, rows = 3, pin = 'topCorners'}), position = {-10, 2, 0}, gravityScale = 0})
        corner:moveVertices({3}, {{-9, 3, 0}}, 1)
        for step = 1, 60 do world:step(1 / 60) end
        positions = collections.newFloatBuffer(rope.vertexCount * 3)
        rope:readPositions(positions)
        flagPositions = collections.newFloatBuffer(flag.vertexCount * 3)
        flag:readPositions(flagPositions)
        cornerPositions = collections.newFloatBuffer(corner.vertexCount * 3)
        corner:readPositions(cornerPositions)
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return tostring(math.abs(positions[1] - hook.position.x) < 0.02)"), "true");
    EXPECT_EQ(fixture.lua("return tostring(flagPositions[35 * 3 + 3] > 0.1)"), "true");
    EXPECT_EQ(fixture.lua("return string.format('%.2f %.2f', cornerPositions[7], cornerPositions[8])"), "-9.00 3.00");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(corner.moveVertices, corner, {5}, {{0, 0, 0}}, 0.5) return message:match('Only.*')"), "Only a pinned vertex of a 3D soft body moves to a target. Pin each vertex before it moves.");
    EXPECT_EQ(fixture.lua("rope:detach(1) rope:setPinned(1, false) return tostring(rope:isPinned(1))"), "false");
    EXPECT_EQ(fixture.lua("flag:applyWind({0, 0, 5}, 1, 1 / 60, {acceleration = false}) return tostring(flag.awake)"), "true");
}

TEST(SoftBody3DTest, SkinsAClothToMatricesOfAFloatBuffer) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        collections = require('haylen.collections')
        identity = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}
        shape = physics3d.newSoftBodyShape({vertices = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, faces = {1, 2, 3}, inverseBinds = identity, skinned = {{vertex = 1, joints = {1}, weights = {1}}, {vertex = 2, joints = {1}, weights = {1}}, {vertex = 3, joints = {1}, weights = {1}, maxDistance = 0.2}}})
        place = nodes.newWorld()
        world = physics3d.world(place, {gravity = {0, 0, 0}})
        cloth = world:addSoftBody({shape = shape})
        joints = collections.newFloatBuffer(16)
        joints:set(1, identity)
        joints[14] = 2
        cloth:skin(joints, true)
        positions = collections.newFloatBuffer(9)
        cloth:readPositions(positions)
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return string.format('%d %.2f %.2f', shape.jointCount, positions[2], positions[4])"), "1 2.00 1.00");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(cloth.skin, cloth, collections.newFloatBuffer(15)) return message:match('The matrices.*')"), "The matrices of the skin of a 3D soft body take sixteen numbers for each joint, column by column.");
}

TEST(SoftBody3DTest, RaisesOnceTheSoftBodyOrItsWorldIsGone) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        shape = physics3d.newRope()
        rope = world:addSoftBody({shape = shape})
        same = rope
        other = world:addSoftBody({shape = shape})
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return tostring(rope == same) .. ' ' .. tostring(rope == other)"), "true false");
    EXPECT_EQ(fixture.lua("rope:destroy() local ok, message = pcall(function() return rope.volume end) return tostring(rope.valid) .. ' ' .. message:match('The 3D soft.*')"), "false The 3D soft body was destroyed.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addSoftBody, world, {shape = shape, stiffness = 1}) return message:match('Unknown.*')"), "Unknown option \"stiffness\".");
    EXPECT_EQ(fixture.lua("world:destroy() local ok, message = pcall(function() return other.awake end) return message:match('The 3D physics.*')"), "The 3D physics world of the soft body was destroyed.");
}

// The template of a soft body on the task pool gives its call up when the owner ends or the cancellation is cancelled first, and the app goes on.
TEST(SoftBody3DTest, GivesUpTheTemplateWhenTheOwnerOrTheCancellationEndsFirst) {
    test::LuaFixture fixture;
    test::GiveUpCheck check(fixture);
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        corners = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}
        giveUp('physics3d.newSoftBodyShapeAsync', 'owner', physics3d.newSoftBodyShapeAsync({vertices = corners, faces = {1, 2, 3}, owner = owner}))
        giveUp('physics3d.newSoftBodyShapeAsync', 'cancel', physics3d.newSoftBodyShapeAsync({vertices = corners, faces = {1, 2, 3}, cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on

    EXPECT_EQ(check.settle(), "");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("physics3d.newSoftBodyShapeAsync({vertices = corners, faces = {1, 2, 3}, owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
}

} // namespace haylen::lua::physics3d
