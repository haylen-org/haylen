#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "support/MeshChecks3D.hpp"

namespace haylen::graphics3d {

// Checks the tools that change meshes on the CPU: welding, simplification, levels of detail, subdivision, hulls, sculpting, sampling, meshlets and lightmap coordinates.
class MeshTools3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static MeshData3D cube() {
        return Primitives3D::box({.tangents = false});
    }

    // The triangles of one level of detail of a mesh, `0` for the mesh itself, as a mesh of their own.
    [[nodiscard]] static MeshData3D levelOf(const MeshData3D& mesh, std::size_t level) {
        const MeshData3D::Submesh range = level == 0 ? mesh.getSubmeshes().front() : mesh.lods[level - 1].submeshes.front();
        MeshData3D part;
        part.positions = mesh.positions;
        part.normals = mesh.normals;
        part.indices.assign(mesh.indices.begin() + range.firstIndex, mesh.indices.begin() + range.firstIndex + range.indexCount);
        return part;
    }
};

TEST_F(MeshTools3DTest, WeldJoinsTheCornersOfABoxOnlyWhenTheirAttributesMayDiffer) {
    const MeshData3D box = cube();

    EXPECT_EQ(box.positions.size(), 24U);
    EXPECT_EQ(MeshTools3D::weld(box, {}).positions.size(), 24U);
    EXPECT_EQ(MeshTools3D::weld(box, {.attributeTolerance = 10.0F}).positions.size(), 8U);
}

TEST_F(MeshTools3DTest, MergePlacesEachMeshAndKeepsItsSubmeshes) {
    const std::array meshes{cube(), cube()};
    const std::array transforms{math::Mat4::compose({2.0F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})};
    const MeshData3D merged = MeshTools3D::merge(meshes, transforms);

    EXPECT_EQ(merged.positions.size(), 48U);
    EXPECT_EQ(merged.getSubmeshes().size(), 2U);
    EXPECT_FLOAT_EQ(merged.positions[0].x, meshes[0].positions[0].x + 2.0F);
}

TEST_F(MeshTools3DTest, SimplifyKeepsTheShareOfTheTriangles) {
    const MeshData3D sphere = Primitives3D::sphere({.radius = 1.0F, .widthSegments = 64, .heightSegments = 32, .tangents = false});
    const MeshTools3D::Simplified simplified = MeshTools3D::simplify(sphere, {.ratio = 0.25F, .maxError = 0.1F});

    EXPECT_LE(test::MeshChecks3D::getTriangleCount(simplified.mesh), test::MeshChecks3D::getTriangleCount(sphere) / 4 + 16);
    EXPECT_GE(simplified.error, 0.0F);
}

TEST_F(MeshTools3DTest, LevelsOfDetailHalveTheirScreenSizes) {
    const MeshData3D sphere = Primitives3D::sphere({.radius = 1.0F, .tangents = false});
    const MeshData3D withLods = MeshTools3D::generateLods(sphere, {.levels = 3, .maxError = 1.0F, .screenSize = 0.4F});

    ASSERT_EQ(withLods.lods.size(), 3U);
    EXPECT_FLOAT_EQ(withLods.lods[0].screenSize, 0.4F);
    EXPECT_FLOAT_EQ(withLods.lods[1].screenSize, 0.2F);
    EXPECT_FLOAT_EQ(withLods.lods[2].screenSize, 0.1F);
}

// Every level of a closed sphere stays one closed surface that faces out, even where the simplifier may move anything, so no level shows a crack or a face turned inside.
TEST_F(MeshTools3DTest, LevelsOfDetailOfAClosedSolidStayClosedAndFaceOut) {
    const MeshData3D sphere = Primitives3D::sphere({.radius = 0.35F, .widthSegments = 24, .heightSegments = 16, .tangents = false});
    const MeshData3D withLods = MeshTools3D::generateLods(sphere, {.levels = 2, .ratio = 0.25F, .maxError = 1.0F, .screenSize = 0.12F});

    ASSERT_EQ(withLods.lods.size(), 2U);
    for (std::size_t level = 0; level <= withLods.lods.size(); ++level) {
        const MeshData3D part = levelOf(withLods, level);
        EXPECT_TRUE(test::MeshChecks3D::isClosed(part)) << "Level " << level;
        EXPECT_GT(test::MeshChecks3D::getVolume(part), 0.0F) << "Level " << level;
    }
}

TEST_F(MeshTools3DTest, SubdivisionMultipliesTheTrianglesAndStaysClosed) {
    const MeshData3D welded = MeshTools3D::weld(cube(), {.attributeTolerance = 10.0F});
    const MeshData3D loop = MeshTools3D::subdivide(welded, MeshTools3D::Subdivision::Loop, 1);
    const MeshData3D smooth = MeshTools3D::subdivide(welded, MeshTools3D::Subdivision::CatmullClark, 1);

    EXPECT_EQ(test::MeshChecks3D::getTriangleCount(loop), 48U);
    EXPECT_TRUE(test::MeshChecks3D::isClosed(loop));
    EXPECT_EQ(test::MeshChecks3D::getTriangleCount(smooth), 72U);
    EXPECT_TRUE(test::MeshChecks3D::isClosed(smooth));
}

TEST_F(MeshTools3DTest, ConvexHullIgnoresTheInnerPoints) {
    std::vector<math::Vec3> points;
    for (const float x : {-0.5F, 0.5F}) {
        for (const float y : {-0.5F, 0.5F}) {
            for (const float z : {-0.5F, 0.5F}) {
                points.push_back({x, y, z});
            }
        }
    }
    points.push_back({0.1F, 0.2F, -0.1F});
    points.push_back({0.0F, 0.0F, 0.0F});
    const MeshData3D hull = MeshTools3D::convexHull(points);

    EXPECT_NEAR(test::MeshChecks3D::getVolume(hull), 1.0F, 1e-4F);
    EXPECT_EQ(test::MeshChecks3D::getTriangleCount(hull), 12U);
}

TEST_F(MeshTools3DTest, UndoPutsBackWhatAStrokeMoved) {
    MeshData3D sphere = Primitives3D::sphere({.radius = 1.0F});
    const std::vector<math::Vec3> before = sphere.positions;
    const MeshTools3D::SculptUndo undo = MeshTools3D::sculpt(sphere, {.center = {0.0F, 1.0F, 0.0F}, .radius = 0.5F, .strength = 0.2F});

    EXPECT_FALSE(undo.vertices.empty());
    EXPECT_NE(sphere.positions, before);
    MeshTools3D::undo(sphere, undo);
    EXPECT_EQ(sphere.positions, before);
}

TEST_F(MeshTools3DTest, StripBecomesAListThatKeepsTheWinding) {
    const std::array<std::uint32_t, 5> strip{0, 1, 2, 3, 4};
    const std::vector<std::uint32_t> list = MeshTools3D::stripToList(strip);

    EXPECT_EQ(list, (std::vector<std::uint32_t>{0, 1, 2, 2, 1, 3, 2, 3, 4}));
}

TEST_F(MeshTools3DTest, TheSameSeedSamplesTheSamePoints) {
    const MeshData3D sphere = Primitives3D::sphere({});
    const std::vector<MeshTools3D::Sample> first = MeshTools3D::samplePoints(sphere, {.count = 32, .seed = 7});
    const std::vector<MeshTools3D::Sample> second = MeshTools3D::samplePoints(sphere, {.count = 32, .seed = 7});

    ASSERT_EQ(first.size(), 32U);
    ASSERT_EQ(second.size(), 32U);
    for (std::size_t index = 0; index < first.size(); ++index) {
        EXPECT_EQ(first[index].position, second[index].position);
    }
}

TEST_F(MeshTools3DTest, MeshletsHoldEveryTriangle) {
    const MeshData3D sphere = Primitives3D::sphere({.tangents = false});
    const MeshTools3D::Meshlets meshlets = MeshTools3D::buildMeshlets(sphere);

    std::size_t triangles = 0;
    for (const MeshTools3D::Meshlet& meshlet : meshlets.meshlets) {
        EXPECT_LE(meshlet.vertexCount, 64U);
        EXPECT_LE(meshlet.triangleCount, 124U);
        triangles += meshlet.triangleCount;
    }
    EXPECT_EQ(triangles, test::MeshChecks3D::getTriangleCount(sphere));
}

TEST_F(MeshTools3DTest, UnwrapPlacesTheLightmapCoordinatesInsideTheImage) {
    const MeshData3D unwrapped = MeshTools3D::unwrap(Primitives3D::torus({.tangents = false}), {.resolution = 256});

    ASSERT_FALSE(unwrapped.uv1.empty());
    for (const math::Vec2 uv : unwrapped.uv1) {
        EXPECT_GE(uv.x, 0.0F);
        EXPECT_LE(uv.x, 1.0F);
        EXPECT_GE(uv.y, 0.0F);
        EXPECT_LE(uv.y, 1.0F);
    }
}

} // namespace haylen::graphics3d
