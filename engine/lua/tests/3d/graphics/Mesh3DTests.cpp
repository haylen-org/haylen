#include <gtest/gtest.h>

#include <string>

#include "support/GiveUpCheck.hpp"
#include "support/GltfFiles.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::graphics3d {

// Makes 3D meshes from Lua on the headless engine from lists and from bytes, with the normals and tangents they generate, their submeshes, draw ranges and updates, and the skins and morph targets that the GPU deforms them by.
class Mesh3DTest : public ::testing::Test {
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

TEST_F(Mesh3DTest, MakesAMeshFromListsWithGeneratedNormalsAndTangents) {
    fixture.runLua("square.generateNormals = math.pi square.generateTangents = true square.submeshes = {{firstIndex = 1, indexCount = 6, material = 2}} mesh = graphics3d.newMesh(square)");

    EXPECT_EQ(lua("return mesh.vertexCount .. ' ' .. mesh.indexCount .. ' ' .. mesh.indexType .. ' ' .. mesh.layout .. ' ' .. tostring(mesh.dynamic)"), "4 6 uint16 interleaved false");
    EXPECT_EQ(lua("return table.concat(mesh.attributes, ' ')"), "position normal tangent uv0");
    EXPECT_EQ(lua("local first = mesh.submeshes[1] return first.firstIndex .. ' ' .. first.indexCount .. ' ' .. first.material"), "1 6 2");
    EXPECT_EQ(lua("return mesh.box.max.x .. ' ' .. mesh.box.max.y .. ' ' .. tostring(mesh.drawRange)"), "1.0 1.0 nil");
}

// Bytes of 32-bit floats and of 16-bit indices read like the lists, and interleaved vertices name the offset of each attribute.
TEST_F(Mesh3DTest, MakesAMeshFromBytes) {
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

TEST_F(Mesh3DTest, UpdatesADynamicMeshAndItsDrawRange) {
    fixture.runLua("square.dynamic = true mesh = graphics3d.newMesh(square)");
    fixture.runLua("mesh:updateVertices({positions = {m.vec3(2, 2, 0)}, uv0 = {m.vec2(1, 0)}, first = 3})");
    fixture.runLua("mesh:updateIndices({1, 2, 4}, 4)");
    fixture.runLua("mesh.drawRange = {firstIndex = 4, indexCount = 3}");
    EXPECT_EQ(lua("return mesh.drawRange.firstIndex .. ' ' .. mesh.drawRange.indexCount"), "4 3");

    fixture.runLua("mesh.drawRange = nil");
    EXPECT_EQ(lua("return tostring(mesh.drawRange)"), "nil");
}

// Only the GPU knows the vertices that a compute program writes, so the app says where they lie, and the program tells the draw how many of them count.
TEST_F(Mesh3DTest, LetsAComputeProgramWriteTheVertices) {
    fixture.runLua("square.dynamic, square.written, square.bounds = true, true, m.box3d({-4, -4, -4}, {4, 4, 4}) mesh = graphics3d.newMesh(square) mesh:markWritten()");
    EXPECT_EQ(lua("return mesh.box.max.x .. ' ' .. #mesh.vertexBuffers .. ' ' .. mesh.drawArguments.size"), "4.0 1 20");

    fixture.runLua("square.bounds = nil");
    EXPECT_NE(lua("graphics3d.newMesh(square)").find("needs the option \"bounds\""), std::string::npos);
}

TEST_F(Mesh3DTest, AnswersWithClearSentencesForWrongMeshes) {
    EXPECT_NE(lua("graphics3d.newMesh({positions = {m.vec3(0, 0, 0)}, uvs = {}})").find("Unknown option \"uvs\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMesh({indices = {1, 2, 3}})").find("A mesh needs the positions of its vertices."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMesh({positions = square.positions, indices = {1, 2, 5}})").find("The index at place 3 of a mesh names a vertex past the last of its 4 vertices."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMesh({positions = square.positions, indices = {0, 1, 2}})").find("A list of the indices of a mesh counts its vertices from 1."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMesh(square):updateIndices({1, 2, 3})").find("Only a dynamic mesh takes new indices. Make the mesh with \"dynamic\" set to true."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMesh({positions = square.positions, normals = {m.vec3(0, 0, 1)}})").find("The attribute \"normal\" of a mesh and its positions differ in count, 1 against 4."), std::string::npos);
    EXPECT_NE(lua("square.shadowVolume = true graphics3d.newMesh(square)").find("A mesh that keeps a shadow volume must be closed, but an edge of it borders one triangle alone."), std::string::npos);
}

// A closed mesh keeps the shadow volume that lights cast through stencil volumes with, and a mesh without the option keeps none.
TEST_F(Mesh3DTest, KeepsTheShadowVolumeOfAClosedMesh) {
    fixture.runLua("closed = graphics3d.newMesh(graphics3d.primitives.box(), {shadowVolume = true}) plain = graphics3d.newMesh(graphics3d.primitives.box())");
    EXPECT_EQ(lua("return tostring(closed.shadowVolume) .. ' ' .. tostring(plain.shadowVolume)"), "true false");
}

// The joints of each vertex count the joints of its skin from 0, as `MeshData3D:attribute` lists them, and their weights become shares that add up to one.
TEST_F(Mesh3DTest, MakesASkinnedAndMorphedMeshFromLists) {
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

// The skin and the morph targets of a file hold a value for each vertex of the file. Flat normals split the vertices of the figure, and each corner of its triangles still bends and moves as the vertex of the file does.
TEST_F(Mesh3DTest, KeepsTheSkinAndTheMorphTargetsOnTheVerticesThatItsNormalsSplit) {
    fixture.package().setFile("content/character.glb", test::TestFiles::bytes(test::GltfFiles::getPackageFiles().at("content/character.glb")));
    // clang-format off
    fixture.runLua(R"(
        animation3d = require('haylen.animation3d')
        gltf = require('haylen.gltf')
        document = gltf.read('character.glb')
        skin = animation3d.skinFromGltf(document, document.skins[1], animation3d.skeletonFromGltf(document, document.skins[1]))
        primitive = document.meshes[1].primitives[1]
        numbers, indices, positions = document:readAccessor(primitive.attributes.POSITION), document:readUnsigned(primitive.indices), {}
        for vertex = 1, #numbers / 3 do
            positions[vertex] = m.vec3(numbers[vertex * 3 - 2], numbers[vertex * 3 - 1], numbers[vertex * 3])
        end
        for place = 1, #indices do
            indices[place] = indices[place] + 1
        end
        options = {positions = positions, indices = indices, keepData = true}
        options.skinWeights = animation3d.skinWeightsFromGltf(document, document.meshes[1], skin, {influences = 8})
        options.morphTargets = animation3d.newMorphTargets(16, {{name = 'bulge', vertices = {2, 6}, positions = {1, 0, 0, 0, 0, 2}}})
        palette = {m.compose({0, 0, 0}), m.compose({0, 5, 0}), m.compose({0, 0, 7})}
        function corners(mesh)
            local data, weights = mesh:data()
            local posed = graphics3d.meshTools.pose(data, {1}, palette, weights)
            local places, found = posed:attribute('position'), {}
            for corner, vertex in ipairs(posed:indices()) do
                found[corner] = places[vertex]
            end
            return found
        end
        whole = graphics3d.newMesh(options)
        options.generateNormals = 0
        split = graphics3d.newMesh(options)
    )");
    // clang-format on

    EXPECT_EQ(lua("return whole.vertexCount .. ' ' .. tostring(split.vertexCount > 16)"), "16 true");
    EXPECT_EQ(lua("local expected, found = corners(whole), corners(split) for corner = 1, 72 do if not found[corner]:approximately(expected[corner]) then return 'corner ' .. corner end end return #found"), "72");
}

// The data of a mesh generates its normals and tangents, lists its triangles, drops the ones without area and measures its bounds again, and a mesh takes bounds that code gives it.
TEST_F(Mesh3DTest, EditsTheDataOfAMeshAndTheBoundsOfAMesh) {
    fixture.runLua("data = graphics3d.newMeshData(square)");
    EXPECT_EQ(lua("return table.concat(data:indices(), ' ') .. ' ' .. tostring(data:has('normal'))"), "1 2 3 1 3 4 false");
    EXPECT_EQ(lua("data:generateNormals() return tostring(data:has('normal')) .. ' ' .. tostring(data:attribute('normal')[1]:approximately({0, 0, 1}))"), "true true");
    EXPECT_EQ(lua("data:generateTangents() local hard = data:copy() hard:generateNormals(0) return tostring(data:has('tangent')) .. ' ' .. tostring(hard:has('tangent'))"), "true false");
    EXPECT_EQ(lua("local flat = graphics3d.newMeshData({positions = square.positions, indices = {1, 2, 3, 1, 1, 2, 1, 2, 3}}) local removed = flat:removeDegenerateTriangles() return removed .. ' ' .. table.concat(flat:indices(), ' ')"), "1 1 2 3 1 2 3");
    EXPECT_EQ(lua("data:recomputeBounds() return data.box.min.x .. ' ' .. data.box.max.y"), "0.0 1.0");

    fixture.runLua("strip = graphics3d.newMesh({positions = square.positions, indices = square.indices, dynamic = true})");
    EXPECT_EQ(lua("strip:setBounds(m.box3d({-1, -1, -1}, {2, 2, 1})) return strip.box.min.x .. ' ' .. strip.box.max.y .. ' ' .. tostring(strip.sphere.radius > 2)"), "-1.0 2.0 true");
    EXPECT_NE(lua("strip:setBounds(m.box3d({1, 1, 1}, {0, 0, 0}))").find("The bounds of a mesh must be a finite box whose largest corner lies on no axis below its smallest corner."), std::string::npos);
}

// A script reads and writes a whole attribute as the numbers of a float buffer and the indices as a data view, and `nil` removes an attribute.
TEST_F(Mesh3DTest, SharesTheAttributesOfItsDataAsBuffersAndViews) {
    fixture.runLua("data = graphics3d.newMeshData(square) heights = data:values('position')");
    EXPECT_EQ(lua("return #heights .. ' ' .. tostring(data:values('normal')) .. ' ' .. data:indexView().size"), "12 nil 24");
    EXPECT_EQ(lua("heights:set(3, 0.5) data:setAttribute('position', heights) data:recomputeBounds() return data:attribute('position')[1].z .. ' ' .. data.box.max.z"), "0.5 0.5");
    EXPECT_EQ(lua("data:setIndices(data:indexView()) data:setIndices({1, 3, 4}) return table.concat(data:indices(), ' ')"), "1 3 4");
    EXPECT_EQ(lua("data:setAttribute('normal', {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}}) local had = data:has('normal') data:setAttribute('normal', nil) return tostring(had) .. ' ' .. tostring(data:has('normal'))"), "true false");
    EXPECT_NE(lua("data:setAttribute('position', require('haylen.collections').newFloatBuffer(10))").find("The attribute \"position\" of a mesh takes 3 numbers for each vertex, but 10 numbers make no whole vertices."), std::string::npos);
    EXPECT_EQ(lua("data:setAttribute('normal', {{0, 0, 1}}) return #data:values('normal') .. ' ' .. #data:values('position')"), "3 12");
}

// A height image moves the vertices of mesh data along their normals, which go since the faces turn.
TEST_F(Mesh3DTest, DisplacesItsDataByAHeightImage) {
    fixture.runLua("graphics = require('haylen.graphics') up = m.vec3(0, 0, 1) data = graphics3d.newMeshData({positions = square.positions, normals = {up, up, up, up}, uv0 = square.uv0, indices = square.indices}) data:displace(graphics.newImage(2, 2, '#FFFFFFFF'), {scale = 0.5})");
    EXPECT_EQ(lua("return data:attribute('position')[1].z .. ' ' .. tostring(data:has('normal'))"), "0.5 false");
    EXPECT_NE(lua("data:displace(graphics.newImage(2, 2), {lift = 1})").find("Unknown option \"lift\"."), std::string::npos);
    EXPECT_NE(lua("data:displace(graphics.newImage(2, 2))").find("A displacement moves the vertices along their normals by the texture coordinates 0, which the mesh lacks."), std::string::npos);
}

// The steps of the data run on the workers and the mesh reaches the GPU on the frame thread, while data that breaks the rules rejects the promise with the sentence of `newMesh`.
TEST_F(Mesh3DTest, MakesAMeshOnTheWorkers) {
    // clang-format off
    fixture.runLua(R"(
        done = false
        async.spawn(function()
            square.generateNormals = math.pi
            square.label = 'Square'
            local mesh = graphics3d.newMeshAsync(square):await()
            local fromData = graphics3d.newMeshAsync(graphics3d.primitives.box(), {pickable = true, contour = false}):await()
            local _, message = graphics3d.newMeshAsync({positions = square.positions, indices = {1, 2, 5}}):await()
            result = mesh.vertexCount .. ' ' .. table.concat(mesh.attributes, ' ') .. ' ' .. tostring(fromData.pickable) .. ' ' .. message
            done = true
        end)
    )");
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return done") == "true"; }));
    EXPECT_EQ(lua("return result"), "4 position normal uv0 true The index at place 3 of a mesh names a vertex past the last of its 4 vertices.");
    EXPECT_NE(lua("graphics3d.newMeshAsync(graphics3d.primitives.box(), {owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
}

TEST_F(Mesh3DTest, GivesUpAMeshWhenTheOwnerOrTheCancellationEndsFirst) {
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

// A pool tells its attributes and its room, and a mesh of the option `pool` takes a place there until its last handle goes away.
TEST_F(Mesh3DTest, KeepsMeshesInAPool) {
    fixture.runLua("pool = graphics3d.newMeshPool({attributes = {'position', 'uv0'}, layout = 'separatePositions', vertices = 8, indices = 12}) square.pool = pool mesh = graphics3d.newMesh(square)");
    EXPECT_EQ(lua("return table.concat(pool.attributes, ' ') .. ' ' .. pool.layout .. ' ' .. pool.vertexCapacity .. ' ' .. pool.indexCapacity"), "position uv0 separatePositions 8 12");
    EXPECT_EQ(lua("return tostring(mesh.pool == pool) .. ' ' .. mesh.indexType .. ' ' .. mesh.layout .. ' ' .. mesh.indexCount"), "true uint32 separatePositions 6");
    EXPECT_EQ(lua("return pool.meshCount .. ' ' .. pool.vertexCount .. ' ' .. pool.indexCount"), "1 4 6");
    EXPECT_EQ(lua("mesh = nil collectgarbage() collectgarbage() return pool.meshCount .. ' ' .. pool.vertexCount"), "0 0");

    EXPECT_NE(lua("graphics3d.newMesh({positions = square.positions, indices = square.indices, pool = pool})").find("A mesh of a pool holds the attributes of the pool and no other, so \"uv0\" must be there."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMeshPool({attributes = {'normal'}})").find("The attributes of a mesh pool must hold \"position\", which every mesh has."), std::string::npos);
    EXPECT_EQ(lua("square.pool = nil return tostring(graphics3d.newMesh(square).pool)"), "nil");
    EXPECT_EQ(lua("local props = graphics3d.newMeshPool() crate = graphics3d.newMesh(graphics3d.primitives.box(), {pool = props}) return tostring(crate.pool == props)"), "true");
}

} // namespace haylen::lua::graphics3d
