#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Ray3D.hpp"

namespace haylen::graphics3d {

// Takes meshes to the null GPU device: the layouts of their vertex buffers, the size of their indices, their bounds and draw ranges, and the updates of dynamic meshes.
class Mesh3DTest : public ::testing::Test {
  protected:
    // A triangle with positions, normals, texture coordinates and colors.
    [[nodiscard]] static MeshData3D triangle() {
        MeshData3D mesh;
        mesh.positions = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 2.0F, 0.0F}};
        mesh.normals = std::vector<math::Vec3>(3, {0.0F, 0.0F, 1.0F});
        mesh.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {0.0F, 0.0F}};
        mesh.colors = std::vector<math::Color>(3, math::Color::white());
        mesh.indices = {0, 1, 2};
        return mesh;
    }

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    graphics::Device device{std::make_unique<gpu::NullDevice>(), jobs};
};

TEST_F(Mesh3DTest, InterleavesTheAttributesOrKeepsThePositionsApart) {
    const Mesh3D interleaved = Mesh3D::create(device, triangle());
    ASSERT_EQ(interleaved.getVertexBuffers().size(), 1U);
    EXPECT_EQ(interleaved.getStrides()[0], 48);
    EXPECT_EQ(interleaved.getVertexBuffers()[0].getSize(), 144U);
    ASSERT_EQ(interleaved.getAttributes().size(), 4U);
    EXPECT_EQ(interleaved.getAttributes()[2].semantic, MeshData3D::Semantic::Uv0);
    EXPECT_EQ(interleaved.getAttributes()[2].offset, 24);
    EXPECT_EQ(interleaved.getAttributes()[3].format, gpu::Device::VertexFormat::Float4);
    EXPECT_FALSE(interleaved.has(MeshData3D::Semantic::Tangent));

    const Mesh3D separate = Mesh3D::create(device, triangle(), {.layout = Mesh3D::Layout::SeparatePositions});
    ASSERT_EQ(separate.getVertexBuffers().size(), 2U);
    EXPECT_EQ(separate.getStrides()[0], 12);
    EXPECT_EQ(separate.getStrides()[1], 36);
    EXPECT_EQ(separate.getAttributes()[1].buffer, 1);
    EXPECT_EQ(separate.getAttributes()[1].offset, 0);
}

// Indices take 16 bits while they reach every vertex, rounded up to whole words of four bytes, and 32 bits when the options ask or the vertices are too many.
TEST_F(Mesh3DTest, PicksTheSizeOfTheIndices) {
    const Mesh3D small = Mesh3D::create(device, triangle());
    EXPECT_EQ(small.getIndexType(), gpu::Device::IndexType::UInt16);
    EXPECT_EQ(small.getIndexBuffer().getSize(), 8U);

    const Mesh3D wide = Mesh3D::create(device, triangle(), {.indexType = gpu::Device::IndexType::UInt32});
    EXPECT_EQ(wide.getIndexBuffer().getSize(), 12U);

    MeshData3D many;
    many.positions.resize(65537);
    many.indices = {0, 1, 65536};
    EXPECT_EQ(Mesh3D::create(device, many).getIndexType(), gpu::Device::IndexType::UInt32);
    EXPECT_THROW((void)Mesh3D::create(device, many, {.indexType = gpu::Device::IndexType::UInt16}), std::invalid_argument);

    MeshData3D unindexed = triangle();
    unindexed.indices.clear();
    EXPECT_EQ(Mesh3D::create(device, unindexed).getIndexCount(), 3U);
}

TEST_F(Mesh3DTest, KeepsItsBoundsSubmeshesAndDrawRange) {
    MeshData3D data = triangle();
    data.submeshes = {{.firstIndex = 0, .indexCount = 3, .material = 2}};
    Mesh3D mesh = Mesh3D::create(device, data);

    EXPECT_EQ(mesh.getBox().max, (math::Vec3{1.0F, 2.0F, 0.0F}));
    ASSERT_EQ(mesh.getSubmeshes().size(), 1U);
    EXPECT_EQ(mesh.getSubmeshes()[0].material, 2U);

    mesh.setDrawRange(Mesh3D::DrawRange{.firstIndex = 0, .indexCount = 3});
    EXPECT_EQ(mesh.getDrawRange()->indexCount, 3U);
    EXPECT_THROW(mesh.setDrawRange(Mesh3D::DrawRange{.firstIndex = 0, .indexCount = 4}), std::invalid_argument);

    mesh.setBounds({{-5.0F, -5.0F, -5.0F}, {5.0F, 5.0F, 5.0F}});
    EXPECT_EQ(mesh.getSphere().center, (math::Vec3{}));
}

// A dynamic mesh takes ranges of vertices and indices, and indices of 16 bits at an odd place write the whole words that hold them, which the null device checks.
TEST_F(Mesh3DTest, UpdatesRangesOfADynamicMesh) {
    MeshData3D data = triangle();
    data.positions.push_back({1.0F, 1.0F, 0.0F});
    data.normals.push_back({0.0F, 0.0F, 1.0F});
    data.uv0.push_back({1.0F, 0.0F});
    data.colors.push_back(math::Color::white());
    data.indices = {0, 1, 2, 1, 3, 2};
    Mesh3D mesh = Mesh3D::create(device, data, {.dynamic = true});

    MeshData3D moved = triangle();
    moved.positions.resize(1);
    moved.normals.resize(1);
    moved.uv0.resize(1);
    moved.colors.resize(1);
    mesh.updateVertices(device, moved, 3);

    const std::array<std::uint32_t, 3> indices{2, 3, 1};
    mesh.updateIndices(device, indices, 3);

    EXPECT_THROW(mesh.updateVertices(device, moved, 4), std::invalid_argument);
    const std::array<std::uint32_t, 1> past{4};
    EXPECT_THROW(mesh.updateIndices(device, past, 0), std::invalid_argument);
    moved.colors.clear();
    EXPECT_THROW(mesh.updateVertices(device, moved, 0), std::invalid_argument);

    Mesh3D fixed = Mesh3D::create(device, data);
    EXPECT_THROW(fixed.updateIndices(device, indices, 0), std::logic_error);
}

TEST_F(Mesh3DTest, PickableMeshReportsWhereARayMeetsIt) {
    const Mesh3D pickable = Mesh3D::create(device, triangle(), {.pickable = true});
    const std::optional<Mesh3D::Hit> hit = pickable.raycast(math::Ray3D{{0.25F, 0.5F, 3.0F}, {0.0F, 0.0F, -1.0F}});

    ASSERT_TRUE(hit.has_value());
    EXPECT_NEAR(hit->distance, 3.0F, 1e-5F);
    EXPECT_TRUE(hit->front);
    EXPECT_EQ(hit->triangle, 0U);
    EXPECT_NEAR(hit->normal.z, 1.0F, 1e-5F);
    EXPECT_NEAR(hit->uv.x, 0.25F, 1e-5F);
    EXPECT_FALSE(pickable.raycast(math::Ray3D{{2.0F, 2.0F, 3.0F}, {0.0F, 0.0F, -1.0F}}).has_value());

    const std::optional<Mesh3D::Hit> back = pickable.raycast(math::Ray3D{{0.25F, 0.5F, -3.0F}, {0.0F, 0.0F, 1.0F}});
    ASSERT_TRUE(back.has_value());
    EXPECT_FALSE(back->front);
    EXPECT_NEAR(back->normal.z, -1.0F, 1e-5F);
}

TEST_F(Mesh3DTest, MeshThatIsNotPickableRefusesRays) {
    const Mesh3D plain = Mesh3D::create(device, triangle());

    EXPECT_FALSE(plain.isPickable());
    EXPECT_THROW(static_cast<void>(plain.raycast(math::Ray3D{{0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, -1.0F}})), std::logic_error);
}

} // namespace haylen::graphics3d
