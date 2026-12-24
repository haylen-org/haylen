#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::graphics3d {

// Checks the meshes of the CPU: their validation sentences, the triangles they drop, normals by angle, tangents of MikkTSpace, bounds and vertices read from bytes.
class MeshData3DTest : public ::testing::Test {
  protected:
    // A square of two triangles on the plane `z = 0`, facing `+z`, with texture coordinates whose `u` runs along `x` and `v` down along `-y`.
    [[nodiscard]] static MeshData3D square() {
        MeshData3D mesh;
        mesh.positions = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {1.0F, 1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
        mesh.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
        mesh.indices = {0, 1, 2, 0, 2, 3};
        return mesh;
    }

    // Two faces of a cube that meet at a right angle along the edge `x = 1, z = 0`, sharing the positions of the edge.
    [[nodiscard]] static MeshData3D corner() {
        MeshData3D mesh;
        mesh.positions = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {1.0F, 1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {1.0F, 0.0F, -1.0F}, {1.0F, 1.0F, -1.0F}};
        mesh.indices = {0, 1, 2, 0, 2, 3, 1, 4, 5, 1, 5, 2};
        return mesh;
    }

    [[nodiscard]] static std::string refusal(const MeshData3D& mesh) {
        try {
            mesh.validate();
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return "";
    }
};

TEST_F(MeshData3DTest, RefusesWhatADrawCannotTakeWithClearSentences) {
    EXPECT_EQ(refusal({}), "A mesh needs the positions of its vertices.");

    MeshData3D mesh = square();
    mesh.normals.resize(3);
    EXPECT_EQ(refusal(mesh), "The attribute \"normal\" of a mesh and its positions differ in count, 3 against 4. Give it one value for each vertex, or none.");

    mesh = square();
    mesh.positions[2].y = std::nanf("");
    EXPECT_EQ(refusal(mesh), "The attribute \"position\" of a mesh holds a number that is not finite at vertex 3.");

    mesh = square();
    mesh.indices[4] = 4;
    EXPECT_EQ(refusal(mesh), "The index at place 5 of a mesh names a vertex past the last of its 4 vertices.");

    mesh = square();
    mesh.indices.pop_back();
    EXPECT_EQ(refusal(mesh), "A mesh draws triangles, so it takes its indices three by three, but it has 5.");

    mesh = square();
    mesh.submeshes = {{.firstIndex = 3, .indexCount = 6, .material = 1}};
    EXPECT_EQ(refusal(mesh), "The submesh 1 of a mesh takes indices past the end of its 6 indices.");

    mesh = square();
    mesh.lods = {{.screenSize = 0.5F, .submeshes = {{.firstIndex = 0, .indexCount = 3, .material = 0}}}, {.screenSize = 0.6F, .submeshes = {{.firstIndex = 0, .indexCount = 3, .material = 0}}}};
    EXPECT_EQ(refusal(mesh), "The levels of detail of a mesh must have screen sizes from 0 to below 1, each below the one before it.");

    mesh = square();
    mesh.lods = {{.screenSize = 0.5F, .submeshes = {}}, {.screenSize = 0.2F, .submeshes = {{.firstIndex = 0, .indexCount = 3, .material = 0}}}};
    EXPECT_EQ(refusal(mesh), "The level of detail 1 of a mesh needs at least one submesh, since only the last level may draw nothing.");

    mesh = square();
    mesh.morphTargets = {{.name = "smile", .positions = std::vector<math::Vec3>(2), .normals = {}, .tangents = {}}};
    EXPECT_EQ(refusal(mesh), "The morph target \"smile\" of a mesh moves 2 positions of a mesh of 4 vertices. Give it one offset for each vertex, or none.");

    mesh = square();
    mesh.joints.resize(4);
    EXPECT_EQ(refusal(mesh), "A mesh with joints needs weights for its vertices, and one with weights needs joints.");
}

// The triangles that repeat a vertex or have no area go, in order, and the submeshes keep the triangles that are left of their ranges.
TEST_F(MeshData3DTest, TakesOutDegenerateTrianglesAndMovesTheSubmeshes) {
    MeshData3D mesh = square();
    mesh.positions.push_back({2.0F, 0.0F, 0.0F});
    mesh.uv0.push_back({1.0F, 1.0F});
    mesh.indices = {0, 1, 2, 0, 0, 3, 0, 1, 4, 0, 2, 3};
    mesh.submeshes = {{.firstIndex = 0, .indexCount = 6, .material = 0}, {.firstIndex = 6, .indexCount = 6, .material = 1}};

    EXPECT_EQ(mesh.removeDegenerateTriangles(), 2U);
    EXPECT_EQ(mesh.indices, (std::vector<std::uint32_t>{0, 1, 2, 0, 2, 3}));
    EXPECT_EQ(mesh.submeshes[0], (MeshData3D::Submesh{.firstIndex = 0, .indexCount = 3, .material = 0}));
    EXPECT_EQ(mesh.submeshes[1], (MeshData3D::Submesh{.firstIndex = 3, .indexCount = 3, .material = 1}));
    EXPECT_EQ(mesh.removeDegenerateTriangles(), 0U);
}

// Below the smoothing angle the two faces of the corner of a cube share their edge with one normal between them, and above it the edge splits into a vertex for each face.
TEST_F(MeshData3DTest, SmoothsNormalsWithinTheAngleAndSplitsSharperEdges) {
    MeshData3D smooth = corner();
    smooth.generateNormals(math::Math::kPi);
    EXPECT_EQ(smooth.getVertexCount(), 6U);
    const math::Vec3 shared = smooth.normals[smooth.indices[1]];
    EXPECT_NEAR(shared.x, std::sqrt(0.5F), 1e-5F);
    EXPECT_NEAR(shared.z, std::sqrt(0.5F), 1e-5F);

    MeshData3D sharp = corner();
    sharp.generateNormals(math::Math::radians(30.0F));
    EXPECT_EQ(sharp.getVertexCount(), 8U);
    EXPECT_NEAR(sharp.normals[sharp.indices[1]].z, 1.0F, 1e-5F);
    EXPECT_NEAR(sharp.normals[sharp.indices[6]].x, 1.0F, 1e-5F);
    EXPECT_EQ(sharp.positions[sharp.indices[1]], sharp.positions[sharp.indices[6]]);
    EXPECT_TRUE(sharp.tangents.empty());
}

// A square whose `u` runs along `x` and whose `v` runs down takes tangents along `x` with a handedness of 1 at every corner, so its bitangent runs up the image, as the normal textures of glTF take it.
TEST_F(MeshData3DTest, ComputesTangentsInTheConventionOfNormalMaps) {
    MeshData3D mesh = square();
    mesh.normals = std::vector<math::Vec3>(4, {0.0F, 0.0F, 1.0F});
    mesh.generateTangents();

    ASSERT_EQ(mesh.tangents.size(), mesh.getVertexCount());
    for (const math::Vec4& tangent : mesh.tangents) {
        EXPECT_NEAR(tangent.x, 1.0F, 1e-5F);
        EXPECT_NEAR(tangent.y, 0.0F, 1e-5F);
        EXPECT_EQ(tangent.w, 1.0F);
    }

    MeshData3D bare = square();
    EXPECT_THROW(bare.generateTangents(), std::invalid_argument);
}

// A part of a model that takes one texel for all its triangles has no direction in the texture, and a tangent of length 0 would turn its lighting into numbers that are not finite, while one that leans along the normal would skew it.
TEST_F(MeshData3DTest, GivesTrianglesWithoutAnAreaInTheTextureTangentsAcrossTheirNormals) {
    for (const math::Vec3 normal : {math::Vec3{0.0F, 0.0F, 1.0F}, math::Vec3{1.0F, 0.0F, 0.0F}, math::Vec3{0.6F, 0.0F, -0.8F}}) {
        MeshData3D mesh = square();
        mesh.uv0 = std::vector<math::Vec2>(4, {0.25F, 0.25F});
        mesh.normals = std::vector<math::Vec3>(4, normal);
        mesh.generateTangents();

        ASSERT_EQ(mesh.tangents.size(), mesh.getVertexCount());
        for (const math::Vec4& tangent : mesh.tangents) {
            const math::Vec3 direction{tangent.x, tangent.y, tangent.z};
            EXPECT_NEAR(direction.getLength(), 1.0F, 1e-5F);
            EXPECT_NEAR(math::Vec3::dot(direction, normal), 0.0F, 1e-5F);
            EXPECT_EQ(tangent.w, 1.0F);
        }
    }
}

// The squares of the normals of a broken file may pass what a float holds, and the mesh still takes tangents that a surface can light with.
TEST_F(MeshData3DTest, GivesNormalsOfAnyLengthTangents) {
    for (const math::Vec3 normal : {math::Vec3{0.0F, 0.0F, 1e25F}, math::Vec3{1e25F, 1e25F, 1e25F}}) {
        MeshData3D mesh = square();
        mesh.normals = std::vector<math::Vec3>(4, normal);
        mesh.generateTangents();

        for (const math::Vec4& tangent : mesh.tangents) {
            EXPECT_NEAR((math::Vec3{tangent.x, tangent.y, tangent.z}.getLength()), 1.0F, 1e-5F);
        }
    }
}

TEST_F(MeshData3DTest, BoundsEveryPosition) {
    MeshData3D mesh = corner();
    mesh.recomputeBounds();
    EXPECT_EQ(mesh.box.min, (math::Vec3{0.0F, 0.0F, -1.0F}));
    EXPECT_EQ(mesh.box.max, (math::Vec3{1.0F, 1.0F, 0.0F}));
    EXPECT_EQ(mesh.sphere.center, (math::Vec3{0.5F, 0.5F, -0.5F}));
    EXPECT_NEAR(mesh.sphere.radius, std::sqrt(0.75F), 1e-6F);
}

// A height image moves each vertex along its normal by the red at its texture coordinates, and the vertices at one position move together along the mean of their normals, so an edge that splits them stays closed.
TEST_F(MeshData3DTest, DisplacesItsVerticesByAHeightImageAndKeepsSplitEdgesClosed) {
    const graphics::Image heights = graphics::Image::fromRendered({255, 255, 255, 255, 0, 0, 0, 255}, 2, 1);
    MeshData3D mesh;
    mesh.positions = {{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
    mesh.normals = {{0.0F, 0.0F, 1.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F}};
    mesh.uv0 = {{0.25F, 0.5F}, {0.25F, 0.5F}, {0.75F, 0.5F}, {0.75F, 0.5F}};
    mesh.indices = {0, 2, 3, 1, 2, 3};

    mesh.displace(heights, {.scale = 0.2F});
    const float along = 0.2F / std::sqrt(2.0F);
    EXPECT_NEAR(mesh.positions[0].x, along, 1e-6F);
    EXPECT_NEAR(mesh.positions[0].z, along, 1e-6F);
    EXPECT_EQ(mesh.positions[0], mesh.positions[1]);
    EXPECT_EQ(mesh.positions[2], (math::Vec3{1.0F, 0.0F, 0.0F}));
    EXPECT_TRUE(mesh.normals.empty());
    EXPECT_NEAR(mesh.box.max.z, along, 1e-6F);

    MeshData3D bare = square();
    EXPECT_THROW(bare.displace(heights, {}), std::invalid_argument);
    bare.normals.assign(bare.positions.size(), math::Vec3{0.0F, 0.0F, 1.0F});
    EXPECT_THROW(bare.displace(heights, {.texCoord = 1}), std::invalid_argument);
    EXPECT_THROW(bare.displace(heights, {.midlevel = std::numeric_limits<float>::infinity()}), std::invalid_argument);
}

// Interleaved bytes of positions and texture coordinates, and indices of 16 bits, read into the arrays of the attributes.
TEST_F(MeshData3DTest, ReadsInterleavedVerticesAndIndicesFromBytes) {
    const std::array<float, 10> vertices{1.0F, 2.0F, 3.0F, 0.25F, 0.75F, 4.0F, 5.0F, 6.0F, 0.5F, 1.0F};
    const std::array<std::uint16_t, 3> indices{1, 0, 1};
    const std::array<MeshData3D::VertexStream, 2> streams{{{.semantic = MeshData3D::Semantic::Position, .offset = 0}, {.semantic = MeshData3D::Semantic::Uv0, .offset = 12}}};

    MeshData3D mesh;
    mesh.readVertices(std::as_bytes(std::span(vertices)), 20, streams);
    mesh.readIndices(std::as_bytes(std::span(indices)), gpu::Device::IndexType::Uint16);

    EXPECT_EQ(mesh.positions, (std::vector<math::Vec3>{{1.0F, 2.0F, 3.0F}, {4.0F, 5.0F, 6.0F}}));
    EXPECT_EQ(mesh.uv0, (std::vector<math::Vec2>{{0.25F, 0.75F}, {0.5F, 1.0F}}));
    EXPECT_EQ(mesh.indices, (std::vector<std::uint32_t>{1, 0, 1}));
    EXPECT_THROW(mesh.readVertices(std::as_bytes(std::span(vertices)), 12, streams), std::invalid_argument);
}

} // namespace haylen::graphics3d
