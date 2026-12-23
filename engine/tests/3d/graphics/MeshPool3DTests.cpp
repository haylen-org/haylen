#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshPool3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Takes meshes into the shared buffers of a pool on the null GPU device: the places they take and give back, the buffers that grow, the indices that count from the start of the pool, and the meshes that a pool refuses.
class MeshPool3DTest : public ::testing::Test {
  protected:
    using Semantic = MeshData3D::Semantic;

    void SetUp() override {
        gpu.setRecordingWrites(true);
    }

    // A strip of triangles with positions and normals.
    [[nodiscard]] static MeshData3D makeStrip(std::uint32_t triangles) {
        MeshData3D mesh;
        for (std::uint32_t vertex = 0; vertex < triangles + 2; ++vertex) {
            mesh.positions.push_back({static_cast<float>(vertex), static_cast<float>(vertex % 2), 0.0F});
            mesh.normals.push_back({0.0F, 0.0F, 1.0F});
        }

        for (std::uint32_t triangle = 0; triangle < triangles; ++triangle) {
            mesh.indices.insert(mesh.indices.end(), {triangle, triangle + 1, triangle + 2});
        }

        return mesh;
    }

    [[nodiscard]] MeshPool3D makePool(std::uint32_t vertices = 64, std::uint32_t indices = 192) {
        return MeshPool3D::create(device, {.attributes = {Semantic::Position, Semantic::Normal}, .vertices = vertices, .indices = indices});
    }

    // The indices that the frame wrote into the buffer at the place.
    [[nodiscard]] std::vector<std::uint32_t> commitAndReadIndices(const Mesh3D& mesh) {
        gpu.commit();
        std::vector<std::uint32_t> indices(mesh.getIndexCount());
        for (const gpu::NullDevice::WrittenBuffer& write : gpu.getLastBufferWrites()) {
            if (write.buffer == mesh.getIndexBuffer().getGpuBuffer() && write.offset == mesh.getFirstIndex() * sizeof(std::uint32_t)) {
                std::memcpy(indices.data(), write.bytes.data(), std::min(write.bytes.size(), indices.size() * sizeof(std::uint32_t)));
            }
        }

        return indices;
    }

    std::unique_ptr<gpu::NullDevice> owned = std::make_unique<gpu::NullDevice>();
    gpu::NullDevice& gpu = *owned;
    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    graphics::Device device{std::move(owned), jobs};
};

// The meshes of a pool share its buffers, each after the one before it, and their indices count from the first vertex of the pool, so one draw reaches them all without a vertex offset.
TEST_F(MeshPool3DTest, LaysMeshesOneAfterAnotherInSharedBuffers) {
    const MeshPool3D pool = makePool();
    const Mesh3D first = Mesh3D::create(device, makeStrip(2), {.pool = &pool});
    const Mesh3D second = Mesh3D::create(device, makeStrip(1), {.pool = &pool});

    EXPECT_TRUE(first.getVertexBuffers()[0] == second.getVertexBuffers()[0]);
    EXPECT_TRUE(first.getIndexBuffer() == second.getIndexBuffer());
    EXPECT_EQ(first.getFirstIndex(), 0U);
    EXPECT_EQ(second.getFirstIndex(), 6U);
    EXPECT_EQ(second.getIndexType(), gpu::Device::IndexType::Uint32);
    EXPECT_EQ(second.getIndexCount(), 3U);
    EXPECT_TRUE(second.getPool() == pool);
    EXPECT_EQ(commitAndReadIndices(second), (std::vector<std::uint32_t>{4, 5, 6}));

    EXPECT_EQ(pool.getMeshCount(), 2U);
    EXPECT_EQ(pool.getVertexCount(), 7U);
    EXPECT_EQ(pool.getIndexCount(), 9U);
    EXPECT_EQ(pool.getVertexCapacity(), 64U);
}

// A place goes back to the pool with the last handle of its mesh, joins the free places beside it and takes the next mesh that fits.
TEST_F(MeshPool3DTest, GivesThePlaceOfAMeshThatEndedToTheNext) {
    const MeshPool3D pool = makePool();
    std::optional<Mesh3D> first = Mesh3D::create(device, makeStrip(2), {.pool = &pool});
    std::optional<Mesh3D> second = Mesh3D::create(device, makeStrip(2), {.pool = &pool});
    const Mesh3D third = Mesh3D::create(device, makeStrip(2), {.pool = &pool});

    const Mesh3D copy = *second;
    second.reset();
    EXPECT_EQ(pool.getMeshCount(), 3U);

    second = copy;
    first.reset();
    EXPECT_EQ(pool.getMeshCount(), 2U);
    EXPECT_EQ(pool.getVertexCount(), 8U);
    EXPECT_EQ(Mesh3D::create(device, makeStrip(1), {.pool = &pool}).getFirstIndex(), 0U);

    // The free place of the first mesh is too small for four triangles, so they lie after the third.
    EXPECT_EQ(Mesh3D::create(device, makeStrip(4), {.pool = &pool}).getFirstIndex(), 18U);
}

TEST_F(MeshPool3DTest, JoinsTheFreePlacesThatTouch) {
    const MeshPool3D pool = makePool();
    std::vector<Mesh3D> meshes;
    for (int index = 0; index < 4; ++index) {
        meshes.push_back(Mesh3D::create(device, makeStrip(2), {.pool = &pool}));
    }

    const Mesh3D last = meshes.back();
    meshes.erase(meshes.begin() + 1);
    meshes.erase(meshes.begin());
    meshes.erase(meshes.begin());
    EXPECT_EQ(pool.getMeshCount(), 1U);
    EXPECT_EQ(Mesh3D::create(device, makeStrip(6), {.pool = &pool}).getFirstIndex(), 0U);
}

// A pool that is full copies its buffers into larger ones, where the meshes it held keep their places.
TEST_F(MeshPool3DTest, GrowsItsBuffersAndKeepsItsMeshes) {
    const MeshPool3D pool = makePool(4, 6);
    const Mesh3D first = Mesh3D::create(device, makeStrip(2), {.pool = &pool});
    const gpu::Device::Buffer before = first.getIndexBuffer().getGpuBuffer();
    const Mesh3D second = Mesh3D::create(device, makeStrip(10), {.pool = &pool});

    EXPECT_FALSE(first.getIndexBuffer().getGpuBuffer() == before);
    EXPECT_TRUE(first.getIndexBuffer() == second.getIndexBuffer());
    EXPECT_EQ(first.getFirstIndex(), 0U);
    EXPECT_EQ(second.getFirstIndex(), 6U);
    EXPECT_EQ(pool.getVertexCapacity(), 16U);
    EXPECT_EQ(pool.getIndexCapacity(), 36U);
    EXPECT_EQ(first.getIndexBuffer().getSize(), 36 * sizeof(std::uint32_t));
}

// A dynamic mesh of a pool writes its ranges at its own place, with indices that count from its own vertices.
TEST_F(MeshPool3DTest, UpdatesADynamicMeshAtItsPlace) {
    const MeshPool3D pool = makePool();
    const Mesh3D before = Mesh3D::create(device, makeStrip(2), {.pool = &pool});
    Mesh3D mesh = Mesh3D::create(device, makeStrip(2), {.dynamic = true, .pool = &pool});
    gpu.commit();

    const std::array<std::uint32_t, 3> indices{3, 2, 1};
    mesh.updateIndices(device, indices, 3);
    const MeshData3D moved = makeStrip(1);
    mesh.updateVertices(device, moved, 1);
    gpu.commit();

    const std::vector<gpu::NullDevice::WrittenBuffer>& writes = gpu.getLastBufferWrites();
    ASSERT_EQ(writes.size(), 2U);
    std::array<std::uint32_t, 3> written{};
    ASSERT_EQ(writes[0].bytes.size(), sizeof(written));
    std::memcpy(written.data(), writes[0].bytes.data(), sizeof(written));
    EXPECT_EQ(writes[0].offset, 9 * sizeof(std::uint32_t));
    EXPECT_EQ(written, (std::array<std::uint32_t, 3>{7, 6, 5}));
    EXPECT_EQ(writes[1].offset, 5U * static_cast<std::size_t>(pool.getStrides()[0]));
}

// The normals that the contours of hard edges follow lie in a buffer of the pool at the vertices of their mesh, which grows with the others, while a mesh of smooth normals keeps none.
TEST_F(MeshPool3DTest, KeepsTheContourNormalsOfItsMeshesAtTheirVertices) {
    const MeshPool3D pool = makePool(8, 12);
    const Mesh3D smooth = Mesh3D::create(device, makeStrip(1), {.pool = &pool});
    EXPECT_FALSE(smooth.getContourNormals().isValid());

    const std::vector<math::Vec3> joined(3, {0.0F, 1.0F, 0.0F});
    const Mesh3D hard = Mesh3D::create(device, makeStrip(1), {.contourNormals = &joined, .pool = &pool});
    ASSERT_TRUE(hard.getContourNormals().isValid());
    EXPECT_FALSE(smooth.getContourNormals().isValid());
    EXPECT_EQ(hard.getContourNormals().getSize(), 8U * Mesh3D::kContourNormalStride);

    const gpu::Device::Buffer normals = hard.getContourNormals().getGpuBuffer();
    gpu.commit();
    const std::vector<gpu::NullDevice::WrittenBuffer>& writes = gpu.getLastBufferWrites();
    EXPECT_TRUE(std::ranges::any_of(writes, [&](const gpu::NullDevice::WrittenBuffer& write) { return write.buffer == normals && write.offset == 3U * Mesh3D::kContourNormalStride; }));

    const Mesh3D large = Mesh3D::create(device, makeStrip(10), {.pool = &pool});
    EXPECT_EQ(hard.getContourNormals().getSize(), static_cast<std::size_t>(pool.getVertexCapacity()) * Mesh3D::kContourNormalStride);
}

TEST_F(MeshPool3DTest, RefusesWhatItsBuffersCannotHold) {
    EXPECT_THROW(static_cast<void>(MeshPool3D::create(device, {.attributes = {Semantic::Normal}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(MeshPool3D::create(device, {.attributes = {Semantic::Position, Semantic::Position}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(MeshPool3D::create(device, {.attributes = {Semantic::Position, Semantic::Joints}})), std::invalid_argument);

    const MeshPool3D pool = makePool();
    MeshData3D bare = makeStrip(1);
    bare.normals.clear();
    EXPECT_THROW(static_cast<void>(Mesh3D::create(device, bare, {.pool = &pool})), std::invalid_argument);

    MeshData3D painted = makeStrip(1);
    painted.colors.assign(3, math::Color::white());
    EXPECT_THROW(static_cast<void>(Mesh3D::create(device, painted, {.pool = &pool})), std::invalid_argument);

    MeshData3D skinned = makeStrip(1);
    skinned.joints.assign(3, {0, 0, 0, 0});
    skinned.weights.assign(3, {1.0F, 0.0F, 0.0F, 0.0F});
    EXPECT_THROW(static_cast<void>(Mesh3D::create(device, skinned, {.pool = &pool})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Mesh3D::create(device, makeStrip(1), {.indexType = gpu::Device::IndexType::Uint16, .pool = &pool})), std::invalid_argument);
    EXPECT_EQ(pool.getMeshCount(), 0U);
}

} // namespace haylen::graphics3d
