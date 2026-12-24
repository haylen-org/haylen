#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/animation/MorphTargets3D.hpp"
#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Ray3D.hpp"

namespace haylen::graphics3d {

// Takes meshes to the null GPU device: the layouts of their vertex buffers, the size of their indices, their bounds and draw ranges, the updates of dynamic meshes, and the skins and morph targets of their deformation images.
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
    EXPECT_EQ(small.getIndexType(), gpu::Device::IndexType::Uint16);
    EXPECT_EQ(small.getIndexBuffer().getSize(), 8U);

    const Mesh3D wide = Mesh3D::create(device, triangle(), {.indexType = gpu::Device::IndexType::Uint32});
    EXPECT_EQ(wide.getIndexBuffer().getSize(), 12U);

    MeshData3D many;
    many.positions.resize(65537);
    many.indices = {0, 1, 65536};
    EXPECT_EQ(Mesh3D::create(device, many).getIndexType(), gpu::Device::IndexType::Uint32);
    EXPECT_THROW(static_cast<void>(Mesh3D::create(device, many, {.indexType = gpu::Device::IndexType::Uint16})), std::invalid_argument);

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

    const std::uint32_t created = mesh.getVersion();
    mesh.setDrawRange(Mesh3D::DrawRange{.firstIndex = 0, .indexCount = 3});
    EXPECT_EQ(mesh.getDrawRange()->indexCount, 3U);
    EXPECT_GT(mesh.getVersion(), created);
    EXPECT_THROW(mesh.setDrawRange(Mesh3D::DrawRange{.firstIndex = 0, .indexCount = 4}), std::invalid_argument);

    mesh.setBounds({{-5.0F, -5.0F, -5.0F}, {5.0F, 5.0F, 5.0F}});
    EXPECT_EQ(mesh.getSphere().center, (math::Vec3{}));
}

// A dynamic mesh takes ranges of vertices and indices, each of which moves its version on, and indices of 16 bits at an odd place write the whole words that hold them, which the null device checks.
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
    const std::uint32_t created = mesh.getVersion();
    mesh.updateVertices(device, moved, 3);
    EXPECT_GT(mesh.getVersion(), created);

    const std::uint32_t moving = mesh.getVersion();
    const std::array<std::uint32_t, 3> indices{2, 3, 1};
    mesh.updateIndices(device, indices, 3);
    EXPECT_GT(mesh.getVersion(), moving);

    EXPECT_THROW(mesh.updateVertices(device, moved, 4), std::invalid_argument);
    const std::array<std::uint32_t, 1> past{4};
    EXPECT_THROW(mesh.updateIndices(device, past, 0), std::invalid_argument);

    // A place near the end of 32 bits is past the mesh on a system whose sizes hold 32 bits too, such as the web.
    constexpr std::uint32_t kLast = std::numeric_limits<std::uint32_t>::max();
    EXPECT_THROW(mesh.updateVertices(device, moved, kLast), std::invalid_argument);
    EXPECT_THROW(mesh.updateIndices(device, indices, kLast), std::invalid_argument);
    EXPECT_THROW(mesh.setDrawRange(Mesh3D::DrawRange{.firstIndex = kLast, .indexCount = 3}), std::invalid_argument);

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

TEST_F(Mesh3DTest, KeepsItsDataOnTheCpuWithTheChangesOfItsUpdates) {
    EXPECT_EQ(Mesh3D::create(device, triangle()).getKeptData(), nullptr);

    MeshData3D data = triangle();
    data.indices.clear();
    Mesh3D mesh = Mesh3D::create(device, data, {.dynamic = true, .keepData = true});
    ASSERT_TRUE(mesh.hasKeptData());
    const std::shared_ptr<const Mesh3D::KeptData> before = mesh.getKeptData();
    EXPECT_EQ(before->data.positions, data.positions);
    EXPECT_EQ(before->data.normals, data.normals);

    // What the mesh handed out stays as it was, and the mesh keeps what each update writes.
    MeshData3D moved;
    moved.positions = {{5.0F, 6.0F, 7.0F}};
    moved.normals = {data.normals.back()};
    moved.uv0 = {data.uv0.back()};
    moved.colors = {data.colors.back()};
    mesh.updateVertices(device, moved, 2);
    mesh.updateIndices(device, std::array<std::uint32_t, 3>{0, 2, 1}, 0);
    EXPECT_EQ(before->data.positions, data.positions);
    EXPECT_TRUE(before->data.indices.empty());
    EXPECT_EQ(mesh.getKeptData()->data.positions[2], (math::Vec3{5.0F, 6.0F, 7.0F}));
    EXPECT_EQ(mesh.getKeptData()->data.positions[1], data.positions[1]);
    EXPECT_EQ(mesh.getKeptData()->data.indices, (std::vector<std::uint32_t>{0, 2, 1}));
}

// The morph targets of the options, which name only the vertices they move, join the data with an offset for every vertex, and the skin weights stay beside it.
TEST_F(Mesh3DTest, KeepsTheSkinAndTheMorphTargetsOfItsOptions) {
    const animation3d::MorphTargets3D targets(3, {{.name = "smile", .vertices = {1}, .positions = {{0.0F, 0.5F, 0.0F}}}});
    std::vector<float> weights(24, 0.0F);
    weights[0] = 1.0F;
    weights[8] = 1.0F;
    weights[16] = 1.0F;
    const animation3d::SkinWeights3D skin(8, std::vector<std::uint16_t>(24, 0), weights, 1);
    const Mesh3D mesh = Mesh3D::create(device, triangle(), {.keepData = true, .skinWeights = &skin, .morphTargets = &targets});
    const std::shared_ptr<const Mesh3D::KeptData> kept = mesh.getKeptData();
    ASSERT_EQ(kept->data.morphTargets.size(), 1U);
    EXPECT_EQ(kept->data.morphTargets[0].name, "smile");
    EXPECT_EQ(kept->data.morphTargets[0].positions, (std::vector<math::Vec3>{{}, {0.0F, 0.5F, 0.0F}, {}}));
    EXPECT_TRUE(kept->data.morphTargets[0].normals.empty());
    ASSERT_TRUE(kept->skinWeights.has_value());
    EXPECT_EQ(kept->skinWeights->getInfluenceCount(), 8U);
}

TEST_F(Mesh3DTest, MeshThatIsNotPickableRefusesRays) {
    const Mesh3D plain = Mesh3D::create(device, triangle());

    EXPECT_FALSE(plain.isPickable());
    EXPECT_THROW(static_cast<void>(plain.raycast(math::Ray3D{{0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, -1.0F}})), std::logic_error);
}

// The joints and weights of the data become a skin of 4 influences whose weights add up to one, its morph targets keep the vertices they move, and both reach a deformation image with the spheres of the joints and the reach of each target.
TEST_F(Mesh3DTest, PacksTheSkinAndTheMorphTargetsOfItsDataIntoADeformationImage) {
    MeshData3D data = triangle();
    data.joints = {{0, 1, 0, 0}, {1, 0, 0, 0}, {2, 0, 0, 0}};
    data.weights = {{2.0F, 2.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F, 0.0F}, {3.0F, 0.0F, 0.0F, 0.0F}};
    data.morphTargets = {{.name = "lift", .positions = {{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F}, {0.0F, 3.0F, 4.0F}}}};
    const Mesh3D mesh = Mesh3D::create(device, data);
    EXPECT_TRUE(mesh.isSkinned());
    EXPECT_TRUE(mesh.hasMorphTargets());
    EXPECT_TRUE(mesh.getDeformationImage().isValid());

    // The header takes the first two texels, each vertex takes two texels of skin, then one texel of range, the one vertex that the target moves takes one entry, and each vertex then takes the texel of its position, which the null device bends in compute programs.
    const Mesh3D::Deformation& deformation = mesh.getDeformation();
    EXPECT_EQ(deformation.jointCount, 3U);
    EXPECT_EQ(deformation.influenceCount, 4U);
    EXPECT_EQ(deformation.morphTargetCount, 1U);
    EXPECT_EQ(deformation.rangesTexel, 8);
    EXPECT_EQ(deformation.entriesTexel, 11);
    EXPECT_EQ(deformation.entryTexels, 1);
    EXPECT_EQ(deformation.positionsTexel, 12);
    EXPECT_FALSE(deformation.morphsNormals);
    EXPECT_FALSE(deformation.morphsTangents);
    ASSERT_EQ(mesh.getMorphReaches().size(), 1U);
    EXPECT_FLOAT_EQ(mesh.getMorphReaches()[0], 5.0F);

    // Joint 1 moves the first two vertices, so its sphere lies between them, while a place of weight 0 moves nothing.
    const std::span<const Mesh3D::JointBounds> joints = mesh.getJointBounds();
    ASSERT_EQ(joints.size(), 3U);
    EXPECT_EQ(joints[1].joint, 1U);
    EXPECT_FLOAT_EQ(joints[1].sphere.center.x, 0.5F);
    EXPECT_FLOAT_EQ(joints[1].sphere.radius, 0.5F);
    EXPECT_FLOAT_EQ(joints[0].sphere.radius, 0.0F);
    EXPECT_FLOAT_EQ(joints[2].sphere.center.y, 2.0F);

    const Mesh3D plain = Mesh3D::create(device, triangle());
    EXPECT_FALSE(plain.isSkinned());
    EXPECT_FALSE(plain.hasMorphTargets());
    EXPECT_FALSE(plain.getDeformationImage().isValid());
}

// Skin weights of 8 influences and sparse morph targets that move normals come through the options for data without joints and targets of its own.
TEST_F(Mesh3DTest, TakesSkinWeightsOfEightInfluencesAndMorphTargetsFromItsOptions) {
    std::vector<std::uint16_t> joints(24, 0);
    std::vector<float> weights(24, 0.0F);
    for (std::size_t vertex = 0; vertex < 3; ++vertex) {
        for (std::size_t place = 0; place < 8; ++place) {
            joints[vertex * 8 + place] = static_cast<std::uint16_t>(place);
            weights[vertex * 8 + place] = 0.125F;
        }
    }

    const animation3d::SkinWeights3D skin(8, joints, weights, 40);
    const animation3d::MorphTargets3D morphs(3, {{.name = "a", .vertices = {1}, .positions = {{1.0F, 0.0F, 0.0F}}, .normals = {{0.0F, 1.0F, 0.0F}}}, {.name = "b", .vertices = {1, 2}, .positions = {{0.0F, 2.0F, 0.0F}, {0.0F, 0.0F, 1.0F}}}});
    const Mesh3D mesh = Mesh3D::create(device, triangle(), {.skinWeights = &skin, .morphTargets = &morphs});
    const Mesh3D::Deformation& deformation = mesh.getDeformation();
    EXPECT_EQ(deformation.jointCount, 40U);
    EXPECT_EQ(deformation.influenceCount, 8U);
    EXPECT_EQ(deformation.morphTargetCount, 2U);
    EXPECT_EQ(deformation.rangesTexel, 14);
    EXPECT_EQ(deformation.entriesTexel, 17);
    EXPECT_EQ(deformation.entryTexels, 2);
    EXPECT_EQ(deformation.positionsTexel, 23);
    EXPECT_TRUE(deformation.morphsNormals);
    EXPECT_FALSE(deformation.morphsTangents);
    EXPECT_EQ(mesh.getJointBounds().size(), 8U);
    ASSERT_EQ(mesh.getMorphReaches().size(), 2U);
    EXPECT_FLOAT_EQ(mesh.getMorphReaches()[1], 2.0F);
}

TEST_F(Mesh3DTest, RefusesASkinOrMorphTargetsItCannotDeform) {
    MeshData3D skinned = triangle();
    skinned.joints = {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}};
    skinned.weights = {{1.0F, 0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F, 0.0F}};
    const animation3d::SkinWeights3D skin(4, std::vector<std::uint16_t>(12, 0), {1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F}, 1);
    const animation3d::MorphTargets3D morphs(4, {{.name = "a", .vertices = {3}, .positions = {{1.0F, 0.0F, 0.0F}}}});
    EXPECT_THROW(static_cast<void>(Mesh3D::create(device, skinned, {.skinWeights = &skin})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Mesh3D::create(device, triangle(), {.morphTargets = &morphs})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Mesh3D::create(device, skinned, {.dynamic = true})), std::invalid_argument);

    skinned.weights[1] = {};
    EXPECT_THROW(static_cast<void>(Mesh3D::create(device, skinned)), std::invalid_argument);
}

// A closed mesh keeps its shadow volume: three copies of each triangle with its normal, the triangles themselves and a quad for each edge, the 12 triangles and 18 edges of a box, while an open mesh, a dynamic one and one without the option keep none.
TEST_F(Mesh3DTest, KeepsTheShadowVolumeOfAClosedMesh) {
    const Mesh3D box = Mesh3D::create(device, Primitives3D::box({}), {.shadowVolume = true});
    const std::optional<Mesh3D::ShadowVolume>& volume = box.getShadowVolume();
    ASSERT_TRUE(volume.has_value());
    EXPECT_EQ(volume->vertices.getSize(), 36U * Mesh3D::kShadowVolumeStride);
    EXPECT_EQ(volume->indexCount, 36U + (18U * 6U));
    EXPECT_FALSE(Mesh3D::create(device, Primitives3D::box({})).getShadowVolume().has_value());

    try {
        static_cast<void>(Mesh3D::create(device, Primitives3D::plane({}), {.shadowVolume = true}));
        ADD_FAILURE() << "An open mesh kept a shadow volume.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string_view(error.what()), "A mesh that keeps a shadow volume must be closed, but an edge of it borders one triangle alone.");
    }

    EXPECT_THROW(static_cast<void>(Mesh3D::create(device, Primitives3D::box({}), {.dynamic = true, .shadowVolume = true})), std::invalid_argument);
}

} // namespace haylen::graphics3d
