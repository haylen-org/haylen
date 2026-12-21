#include <gtest/gtest.h>

#include <string>

#include "support/GiveUpCheck.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Makes 3D meshes from Lua on the headless engine from lists and from bytes, with the normals and tangents they generate, their submeshes, draw ranges and updates, and the skins and morph targets that the GPU deforms them by.
class Mesh3DLuaTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            async = require('async')
            m = require('haylen.math')
            graphics3d = require('haylen.graphics3d')
            square = {
                positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(1, 1, 0), m.vec3(0, 1, 0)},
                uv0 = {m.vec2(0, 1), m.vec2(1, 1), m.vec2(1, 0), m.vec2(0, 0)},
                indices = {1, 2, 3, 1, 3, 4},
            }
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(Mesh3DLuaTest, MakesAMeshFromListsWithGeneratedNormalsAndTangents) {
    fixture.runLua("square.generateNormals = math.pi square.generateTangents = true square.submeshes = {{firstIndex = 1, indexCount = 6, material = 2}} mesh = graphics3d.newMesh(square)");

    EXPECT_EQ(lua("return mesh.vertexCount .. ' ' .. mesh.indexCount .. ' ' .. mesh.indexType .. ' ' .. mesh.layout .. ' ' .. tostring(mesh.dynamic)"), "4 6 uint16 interleaved false");
    EXPECT_EQ(lua("return table.concat(mesh.attributes, ' ')"), "position normal tangent uv0");
    EXPECT_EQ(lua("local first = mesh.submeshes[1] return first.firstIndex .. ' ' .. first.indexCount .. ' ' .. first.material"), "1 6 2");
    EXPECT_EQ(lua("return mesh.box.max.x .. ' ' .. mesh.box.max.y .. ' ' .. tostring(mesh.drawRange)"), "1.0 1.0 nil");
}

// Bytes of 32-bit floats and of 16-bit indices read like the lists, and interleaved vertices name the offset of each attribute.
TEST_F(Mesh3DLuaTest, MakesAMeshFromBytes) {
    // clang-format off
    fixture.runLua(R"(
        local floats = string.pack('<fffffffff', 0, 0, 0, 1, 0, 0, 0, 1, 0)
        local indices = string.pack('<I2I2I2I2', 0, 1, 2, 0)
        fromBytes = graphics3d.newMesh({positions = floats, indices = indices:sub(1, 6), indexType = 'uint16'})
        local interleaved = string.pack('<fffff', 0, 0, 0, 0, 1) .. string.pack('<fffff', 1, 0, 0, 1, 1) .. string.pack('<fffff', 0, 1, 0, 0, 0)
        fromVertices = graphics3d.newMesh({vertices = {data = interleaved, stride = 20, attributes = {position = 0, uv0 = 12}}, layout = 'separatePositions'})
    )");
    // clang-format on

    EXPECT_EQ(lua("return fromBytes.vertexCount .. ' ' .. fromBytes.indexCount .. ' ' .. fromBytes.indexType"), "3 3 uint16");
    EXPECT_EQ(lua("local buffer = require('haylen.collections').newFloatBuffer(9) buffer:set(1, 0, 0, 0, 1, 0, 0, 0, 1, 0) return graphics3d.newMesh({positions = buffer}).vertexCount"), "3");
    EXPECT_EQ(lua("return fromVertices.vertexCount .. ' ' .. fromVertices.layout .. ' ' .. table.concat(fromVertices.attributes, ' ')"), "3 separatePositions position uv0");
}

TEST_F(Mesh3DLuaTest, UpdatesADynamicMeshAndItsDrawRange) {
    fixture.runLua("square.dynamic = true mesh = graphics3d.newMesh(square)");
    fixture.runLua("mesh:updateVertices({positions = {m.vec3(2, 2, 0)}, uv0 = {m.vec2(1, 0)}, first = 3})");
    fixture.runLua("mesh:updateIndices({1, 2, 4}, 4)");
    fixture.runLua("mesh.drawRange = {firstIndex = 4, indexCount = 3}");
    EXPECT_EQ(lua("return mesh.drawRange.firstIndex .. ' ' .. mesh.drawRange.indexCount"), "4 3");

    fixture.runLua("mesh.drawRange = nil");
    EXPECT_EQ(lua("return tostring(mesh.drawRange)"), "nil");
}

TEST_F(Mesh3DLuaTest, AnswersWithClearSentencesForWrongMeshes) {
    EXPECT_NE(lua("graphics3d.newMesh({positions = {m.vec3(0, 0, 0)}, uvs = {}})").find("Unknown option \"uvs\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMesh({indices = {1, 2, 3}})").find("A mesh needs the positions of its vertices."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMesh({positions = square.positions, indices = {1, 2, 5}})").find("The index at place 3 of a mesh names a vertex past the last of its 4 vertices."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMesh({positions = square.positions, indices = {0, 1, 2}})").find("A list of the indices of a mesh counts its vertices from 1."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMesh(square):updateIndices({1, 2, 3})").find("Only a dynamic mesh takes new indices. Make the mesh with \"dynamic\" set to true."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMesh({positions = square.positions, normals = {m.vec3(0, 0, 1)}})").find("The attribute \"normal\" of a mesh and its positions differ in count, 1 against 4."), std::string::npos);
}

// The joints of each vertex count the joints of its skin from 0, as `MeshData3D:attribute` lists them, and their weights become shares that add up to one.
TEST_F(Mesh3DLuaTest, MakesASkinnedAndMorphedMeshFromLists) {
    // clang-format off
    fixture.runLua(R"(
        animation3d = require('haylen.animation3d')
        square.joints = {{0, 0, 0, 0}, {0, 0, 0, 0}, {2, 0, 0, 0}, {1, 2, 0, 0}}
        square.weights = {m.vec4(1, 0, 0, 0), m.vec4(1, 0, 0, 0), m.vec4(1, 0, 0, 0), m.vec4(2, 2, 0, 0)}
        skinned = graphics3d.newMesh(square)
        data = graphics3d.newMeshData(square)
        morphed = graphics3d.newMesh({positions = square.positions, indices = square.indices, morphTargets = animation3d.newMorphTargets(4, {{name = 'lift', vertices = {3}, positions = {0, 1, 0}}})})
    )");
    // clang-format on
    EXPECT_EQ(lua("return skinned.jointCount .. ' ' .. skinned.influenceCount .. ' ' .. skinned.morphTargetCount .. ' ' .. table.concat(data:attribute('joints')[4], ' ')"), "3 4 0 1 2 0 0");
    EXPECT_EQ(lua("return morphed.jointCount .. ' ' .. morphed.morphTargetCount"), "0 1");
    EXPECT_NE(lua("square.joints[2] = {0, -1, 0, 0} graphics3d.newMesh(square)").find("The joints of vertex 2 of a mesh are four whole numbers from 0 to 65535, the joints of its skin counted from 0."), std::string::npos);
    EXPECT_NE(lua("square.joints[2] = {0, 0, 0, 0} square.weights[2] = m.vec4(0, 0, 0, 0) graphics3d.newMesh(square)").find("The weights of vertex 2 of the mesh add up to 0"), std::string::npos);
    EXPECT_NE(lua("square.weights[2] = m.vec4(1, 0, 0, 0) square.dynamic = true graphics3d.newMesh(square)").find("A dynamic mesh takes no skin and no morph targets"), std::string::npos);
}

// The steps of the data run on the workers and the mesh reaches the GPU on the frame thread, while data that breaks the rules rejects the promise with the sentence of `newMesh`.
TEST_F(Mesh3DLuaTest, MakesAMeshOnTheWorkers) {
    // clang-format off
    fixture.runLua(R"(
        done = false
        async.spawn(function()
            square.generateNormals = math.pi
            square.label = 'Square'
            local mesh = graphics3d.newMeshAsync(square):await()
            local fromData = graphics3d.newMeshAsync(graphics3d.primitives.box(), {pickable = true}):await()
            local _, message = graphics3d.newMeshAsync({positions = square.positions, indices = {1, 2, 5}}):await()
            result = mesh.vertexCount .. ' ' .. table.concat(mesh.attributes, ' ') .. ' ' .. tostring(fromData.pickable) .. ' ' .. message
            done = true
        end)
    )");
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return done") == "true"; }));
    EXPECT_EQ(lua("return result"), "4 position normal uv0 true The index at place 3 of a mesh names a vertex past the last of its 4 vertices.");
    EXPECT_NE(lua("graphics3d.newMeshAsync(square, {owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
}

TEST_F(Mesh3DLuaTest, GivesUpAMeshWhenTheOwnerOrTheCancellationEndsFirst) {
    test::GiveUpCheck check(fixture);
    // clang-format off
    fixture.runLua(R"(
        giveUp('graphics3d.newMeshAsync', 'owner', graphics3d.newMeshAsync({positions = square.positions, owner = owner}))
        giveUp('graphics3d.newMeshAsync', 'cancel', graphics3d.newMeshAsync(graphics3d.primitives.box(), {cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on

    EXPECT_EQ(check.settle(), "");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::graphics3d
