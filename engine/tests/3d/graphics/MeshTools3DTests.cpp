#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Spline3D.hpp"
#include "support/MeshChecks3D.hpp"

namespace haylen::graphics3d {

// Checks the tools that change meshes on the CPU: welding, simplification, levels of detail, subdivision, hulls, bends, sculpting, sampling, meshlets, quantized vertices and lightmaps.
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

    // Two triangles apart from each other on the ground, the second with three times the area of the first.
    [[nodiscard]] static MeshData3D twoTriangles() {
        MeshData3D mesh;
        mesh.positions = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -1.0F}, {5.0F, 0.0F, 0.0F}, {8.0F, 0.0F, 0.0F}, {5.0F, 0.0F, -1.0F}};
        mesh.recomputeBounds();
        return mesh;
    }

    // One vertex with every attribute, whose numbers lie between the steps of the integers of 8 bits.
    [[nodiscard]] static MeshData3D fullVertex() {
        MeshData3D mesh;
        mesh.positions = {{1.25F, -2.5F, 0.375F}};
        mesh.normals = {math::Vec3{0.3F, -0.5F, -0.8F}.getNormalized()};
        mesh.tangents = {math::Vec4::fromVec3(math::Vec3{0.7F, 0.2F, 0.1F}.getNormalized(), -1.0F)};
        mesh.uv0 = {{0.123F, 0.987F}};
        mesh.uv1 = {{0.5F, 0.25F}};
        mesh.colors = {{0.1F, 0.6F, 0.9F, 0.4F}};
        mesh.joints = {{3, 200, 7, 0}};
        mesh.weights = {{0.41F, 0.33F, 0.16F, 0.1F}};
        mesh.barycentrics = {{0.5F, 0.25F, 0.125F}};
        return mesh;
    }

    [[nodiscard]] static float measureArea(std::span<const math::Vec3> points, std::span<const std::uint32_t> corners) {
        float area = 0.0F;
        for (std::size_t corner = 0; corner + 2 < corners.size(); corner += 3) {
            const math::Vec3 first = points[corners[corner]];
            area += math::Vec3::cross(points[corners[corner + 1]] - first, points[corners[corner + 2]] - first).getLength() * 0.5F;
        }
        return area;
    }

    // The red light that a bilinear sampler reads from the lightmap at the texture coordinates.
    [[nodiscard]] static float sampleLight(const MeshTools3D::Lightmap& lightmap, math::Vec2 coordinates) {
        const float x = std::clamp(coordinates.x * static_cast<float>(lightmap.width) - 0.5F, 0.0F, static_cast<float>(lightmap.width - 1));
        const float y = std::clamp(coordinates.y * static_cast<float>(lightmap.height) - 0.5F, 0.0F, static_cast<float>(lightmap.height - 1));
        const int left = static_cast<int>(x);
        const int top = static_cast<int>(y);
        // clang-format off
        const auto read = [&lightmap](int column, int row) {
            return lightmap.texels[static_cast<std::size_t>(std::min(row, lightmap.height - 1) * lightmap.width + std::min(column, lightmap.width - 1)) * 4];
        };
        // clang-format on

        const float upper = std::lerp(read(left, top), read(left + 1, top), x - static_cast<float>(left));
        const float lower = std::lerp(read(left, top + 1), read(left + 1, top + 1), x - static_cast<float>(left));
        return std::lerp(upper, lower, y - static_cast<float>(top));
    }
};

TEST_F(MeshTools3DTest, WeldJoinsTheCornersOfABoxOnlyWhenTheirAttributesMayDiffer) {
    const MeshData3D box = cube();

    EXPECT_EQ(box.positions.size(), 24U);
    EXPECT_EQ(MeshTools3D::weld(box, {}).positions.size(), 24U);
    EXPECT_EQ(MeshTools3D::weld(box, {.attributeTolerance = 10.0F}).positions.size(), 8U);
}

// A mesh without indices draws its vertices in order, so vertices that stay behind would draw triangles that the mesh never had.
TEST_F(MeshTools3DTest, AWeldWiderThanTheMeshLeavesAnEmptyMesh) {
    const MeshData3D welded = MeshTools3D::weld(cube(), {.tolerance = 10.0F, .attributeTolerance = 10.0F});

    EXPECT_TRUE(welded.positions.empty());
    EXPECT_EQ(welded.getIndexCount(), 0U);
}

// A weld wider than the small triangles at the poles of a sphere pulls their corners together, and the triangles that lost their area go.
TEST_F(MeshTools3DTest, WeldLeavesNoTriangleWithoutArea) {
    const MeshData3D sphere = Primitives3D::sphere({.radius = 1.0F, .widthSegments = 48, .heightSegments = 24, .tangents = false});
    const MeshData3D welded = MeshTools3D::weld(sphere, {.tolerance = 0.05F, .attributeTolerance = 10.0F});

    ASSERT_LT(test::MeshChecks3D::getTriangleCount(welded), test::MeshChecks3D::getTriangleCount(sphere));
    for (std::size_t corner = 0; corner < welded.getIndexCount(); corner += 3) {
        const math::Vec3 a = welded.positions[welded.getCorner(corner)];
        const math::Vec3 face = math::Vec3::cross(welded.positions[welded.getCorner(corner + 1)] - a, welded.positions[welded.getCorner(corner + 2)] - a);
        EXPECT_GT(face.getLength(), 0.0F) << "at the triangle " << corner / 3;
    }
}

TEST_F(MeshTools3DTest, MergePlacesEachMeshAndKeepsItsSubmeshes) {
    const std::array meshes{cube(), cube()};
    const std::array transforms{math::Mat4::compose({2.0F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})};
    const MeshData3D merged = MeshTools3D::merge(meshes, transforms);

    EXPECT_EQ(merged.positions.size(), 48U);
    EXPECT_EQ(merged.getSubmeshes().size(), 2U);
    EXPECT_FLOAT_EQ(merged.positions[0].x, meshes[0].positions[0].x + 2.0F);
}

// A matrix that squashes a mesh onto a plane has no inverse, and its normals still point along the axis that it squashes.
TEST_F(MeshTools3DTest, MergeKeepsTheNormalsOfAMeshThatItsPlaceSquashesFlat) {
    const std::array meshes{Primitives3D::plane({.tangents = false})};
    const std::array transforms{math::Mat4::compose({}, math::Quat::identity(), {4.0F, 0.0F, 4.0F})};
    const MeshData3D merged = MeshTools3D::merge(meshes, transforms);

    ASSERT_FALSE(merged.normals.empty());
    EXPECT_TRUE(std::ranges::all_of(merged.normals, [](math::Vec3 normal) { return normal == math::Vec3::up(); }));
}

// A house of 500 blocks of one stone and a door of two materials, whose frame is of the same stone, draws with its two materials and not once for each block.
TEST_F(MeshTools3DTest, MergeDrawsThePartsThatShareASlotAtOnce) {
    static constexpr std::array<std::uint32_t, 1> kStone{0};
    static constexpr std::array<std::uint32_t, 2> kDoor{1, 0};
    const MeshData3D block = cube();
    MeshData3D door = cube();
    const auto count = static_cast<std::uint32_t>(block.indices.size());
    door.submeshes = {{0, count / 2, 0}, {count / 2, count / 2, 1}};
    std::vector<MeshTools3D::PlacedMesh> parts(500, {.mesh = &block, .slots = kStone});
    parts.insert(parts.begin() + 250, {.mesh = &door, .slots = kDoor});

    const MeshData3D house = MeshTools3D::merge(parts);
    EXPECT_EQ(house.submeshes, (std::vector<MeshData3D::Submesh>{{0, count * 500 + count / 2, 0}, {count * 500 + count / 2, count / 2, 1}}));
    EXPECT_TRUE(std::ranges::equal(std::span(house.indices).last(count / 2), std::span(door.indices).first(count / 2), {}, {}, [&block](std::uint32_t index) { return index + static_cast<std::uint32_t>(block.positions.size() * 250); }));

    // A list that leaves a slot of its mesh out names the part.
    parts[250].slots = kStone;
    try {
        static_cast<void>(MeshTools3D::merge(parts));
        FAIL() << "The merge took one slot for a door of two.";
    } catch (const std::invalid_argument& error) {
        EXPECT_NE(std::string(error.what()).find("The part 251 of a merge, counted from 1, has 2 material slots, but its list of slots holds 1."), std::string::npos) << error.what();
    }

    // No slot follows the highest one, so the next part never lands on the first slots.
    static constexpr std::array<std::uint32_t, 1> kHighest{std::numeric_limits<std::uint32_t>::max() - 1};
    EXPECT_THROW(static_cast<void>(MeshTools3D::merge(std::array{MeshTools3D::PlacedMesh{.mesh = &block, .slots = kHighest}, MeshTools3D::PlacedMesh{.mesh = &block}})), std::invalid_argument);
}

// The faces of a box with hard edges share no vertex, only positions, so a part that followed the vertices would be a face.
TEST_F(MeshTools3DTest, SeparateTakesEachSolidOutWhole) {
    MeshData3D box = cube();
    const auto half = static_cast<std::uint32_t>(box.indices.size() / 2);
    box.submeshes = {{0, half, 0}, {half, half, 1}};
    const std::array<MeshData3D, 2> boxes{box, box};
    const std::array<math::Mat4, 2> places{math::Mat4{}, math::Mat4::compose({3.0F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})};
    const std::vector<MeshData3D> parts = MeshTools3D::separate(MeshTools3D::merge(boxes, places));

    ASSERT_EQ(parts.size(), 2U);
    for (std::size_t part = 0; part < parts.size(); ++part) {
        EXPECT_EQ(parts[part].positions.size(), box.positions.size());
        EXPECT_EQ(parts[part].indices.size(), box.indices.size());
        EXPECT_FLOAT_EQ(parts[part].box.getCenter().x, 3.0F * static_cast<float>(part));
        const auto slot = static_cast<std::uint32_t>(part * 2);
        EXPECT_EQ(parts[part].submeshes, (std::vector<MeshData3D::Submesh>{{0, half, slot}, {half, half, slot + 1}}));
    }
}

TEST_F(MeshTools3DTest, SimplifyKeepsTheShareOfTheTriangles) {
    const MeshData3D sphere = Primitives3D::sphere({.radius = 1.0F, .widthSegments = 64, .heightSegments = 32, .tangents = false});
    const MeshTools3D::Simplified simplified = MeshTools3D::simplify(sphere, {.ratio = 0.25F, .maxError = 0.1F});

    EXPECT_LE(test::MeshChecks3D::getTriangleCount(simplified.mesh), test::MeshChecks3D::getTriangleCount(sphere) / 4 + 16);
    EXPECT_GE(simplified.error, 0.0F);
}

// The points of a simplified sphere stay near the sphere when the error allows little, however few triangles the ratio asks for.
TEST_F(MeshTools3DTest, SimplifyStopsAtItsError) {
    static constexpr float kMaxError = 0.02F;
    const MeshData3D sphere = Primitives3D::sphere({.radius = 1.0F, .widthSegments = 64, .heightSegments = 32, .tangents = false});
    const MeshTools3D::Simplified simplified = MeshTools3D::simplify(sphere, {.ratio = 0.0F, .maxError = kMaxError, .absoluteError = true});

    EXPECT_LE(simplified.error, kMaxError);
    ASSERT_LT(test::MeshChecks3D::getTriangleCount(simplified.mesh), test::MeshChecks3D::getTriangleCount(sphere) / 2);
    for (const MeshTools3D::Sample& sample : MeshTools3D::samplePoints(simplified.mesh, {.count = 2000})) {
        EXPECT_NEAR(sample.position.getLength(), 1.0F, kMaxError * 4.0F);
    }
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

// The poles of many models hold triangles with two corners at one position.
TEST_F(MeshTools3DTest, SubdivisionLeavesOutTheTrianglesThatCoverNothing) {
    const MeshData3D welded = MeshTools3D::weld(cube(), {.attributeTolerance = 10.0F});
    MeshData3D folded = welded;
    folded.indices.insert(folded.indices.end(), {0, 0, 1});
    folded.submeshes.clear();

    const MeshData3D smooth = MeshTools3D::subdivide(folded, MeshTools3D::Subdivision::Loop, 2);
    EXPECT_EQ(smooth.positions, MeshTools3D::subdivide(welded, MeshTools3D::Subdivision::Loop, 2).positions);
    EXPECT_TRUE(test::MeshChecks3D::isClosed(smooth));
}

TEST_F(MeshTools3DTest, SplitGivesAnEmptyMeshForASubmeshWithoutTriangles) {
    MeshData3D mesh = twoTriangles();
    mesh.submeshes = {{0, 3, 0}, {3, 0, 1}, {3, 3, 2}};
    const std::vector<MeshData3D> parts = MeshTools3D::splitSubmeshes(mesh);

    ASSERT_EQ(parts.size(), 3U);
    EXPECT_EQ(parts[1].getIndexCount(), 0U);
    EXPECT_EQ(parts[2].getIndexCount(), 3U);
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

TEST_F(MeshTools3DTest, TheSeedPicksThePointsOfItsSamples) {
    const MeshData3D sphere = Primitives3D::sphere({});
    const std::vector<MeshTools3D::Sample> first = MeshTools3D::samplePoints(sphere, {.count = 32, .seed = 7});
    const std::vector<MeshTools3D::Sample> second = MeshTools3D::samplePoints(sphere, {.count = 32, .seed = 7});
    const std::vector<MeshTools3D::Sample> other = MeshTools3D::samplePoints(sphere, {.count = 32, .seed = 8});

    ASSERT_EQ(first.size(), 32U);
    EXPECT_TRUE(std::ranges::equal(first, second, {}, &MeshTools3D::Sample::position, &MeshTools3D::Sample::position));
    EXPECT_FALSE(std::ranges::equal(first, other, {}, &MeshTools3D::Sample::position, &MeshTools3D::Sample::position));
}

TEST_F(MeshTools3DTest, SamplesSpreadByTheAreaAndTheWeights) {
    const MeshData3D mesh = twoTriangles();
    static constexpr std::size_t kCount = 8000;
    const std::vector<MeshTools3D::Sample> even = MeshTools3D::samplePoints(mesh, {.count = kCount});
    const auto onFirst = std::ranges::count(even, 0U, &MeshTools3D::Sample::triangle);
    EXPECT_NEAR(static_cast<double>(onFirst) / static_cast<double>(kCount), 0.25, 0.03);

    // A weight three times as large on the first triangle makes up for its area, and a weight of 0 keeps every point away.
    const std::vector<MeshTools3D::Sample> weighted = MeshTools3D::samplePoints(mesh, {.count = kCount, .weights = {3.0F, 3.0F, 3.0F, 1.0F, 1.0F, 1.0F}});
    EXPECT_NEAR(static_cast<double>(std::ranges::count(weighted, 0U, &MeshTools3D::Sample::triangle)) / static_cast<double>(kCount), 0.5, 0.03);
    const std::vector<MeshTools3D::Sample> bare = MeshTools3D::samplePoints(mesh, {.count = 200, .weights = {1.0F, 1.0F, 1.0F, 0.0F, 0.0F, 0.0F}});
    EXPECT_EQ(std::ranges::count(bare, 1U, &MeshTools3D::Sample::triangle), 0);
}

// A beam bent along a quarter of a flat circle keeps its heights and its distances to the middle of the circle, so it neither twists nor narrows.
TEST_F(MeshTools3DTest, BendFollowsAFlatCurveWithoutTwist) {
    static constexpr float kRadius = 4.0F;
    const math::Spline3D curve = math::Spline3D::arc({kRadius, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F}, {0.0F, -1.0F, 0.0F}, math::Math::kHalfPi);
    MeshData3D beam = MeshTools3D::tessellate(Primitives3D::box({.size = {0.5F, 0.25F, 1.0F}, .tangents = false}), 0.2F);

    // The bend reads the length of the positions, so bounds that nobody computed again change nothing.
    beam.box = {};
    const MeshData3D bent = MeshTools3D::bend(beam, curve, {.stretch = true});

    ASSERT_EQ(bent.positions.size(), beam.positions.size());
    for (std::size_t vertex = 0; vertex < beam.positions.size(); ++vertex) {
        const math::Vec3 before = beam.positions[vertex];
        const math::Vec3 after = bent.positions[vertex];
        EXPECT_NEAR(after.y, before.y, 1e-3F);
        EXPECT_NEAR(std::hypot(after.x - kRadius, after.z), kRadius - before.x, 1e-2F);
        EXPECT_NEAR(bent.normals[vertex].getLength(), 1.0F, 1e-4F);
        EXPECT_NEAR(bent.normals[vertex].y, beam.normals[vertex].y, 1e-3F);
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

// The submeshes of a file lie in any order in its indices, so the last one may come before the first.
TEST_F(MeshTools3DTest, MeshletsReadSubmeshesInAnyOrder) {
    MeshData3D box = cube();
    const auto half = static_cast<std::uint32_t>(box.indices.size() / 2);
    box.submeshes = {{half, half, 0}, {0, half, 1}};
    const MeshTools3D::Meshlets meshlets = MeshTools3D::buildMeshlets(box);

    EXPECT_EQ(meshlets.triangles.size(), box.indices.size());
}

// The app makes the image that the unwrap names, so its charts lie inside it with the texels that a meter was to take.
TEST_F(MeshTools3DTest, UnwrapPlacesTheChartsInTheImageThatItNames) {
    const MeshData3D torus = Primitives3D::torus({.tangents = false});
    const MeshTools3D::Unwrapped square = MeshTools3D::unwrap(torus, {.resolution = 256});
    EXPECT_EQ(square.width, 256);
    EXPECT_EQ(square.height, 256);

    const MeshTools3D::Unwrapped dense = MeshTools3D::unwrap(torus, {.resolution = 1024, .density = 32.0F});
    EXPECT_LT(dense.width, 1024);
    EXPECT_LT(dense.height, 1024);
    std::vector<math::Vec3> texels;
    for (const math::Vec2 uv : dense.mesh.uv1) {
        texels.push_back({uv.x * static_cast<float>(dense.width), uv.y * static_cast<float>(dense.height), 0.0F});
    }
    EXPECT_NEAR(std::sqrt(measureArea(texels, dense.mesh.indices) / measureArea(dense.mesh.positions, dense.mesh.indices)), 32.0F, 2.0F);

    for (const MeshTools3D::Unwrapped* unwrapped : {&square, &dense}) {
        ASSERT_FALSE(unwrapped->mesh.uv1.empty());
        for (const math::Vec2 uv : unwrapped->mesh.uv1) {
            EXPECT_GE(uv.x, 0.0F);
            EXPECT_LE(uv.x, 1.0F);
            EXPECT_GE(uv.y, 0.0F);
            EXPECT_LE(uv.y, 1.0F);
        }
    }
}

// Every attribute reads back from the bytes of each format it takes within the steps of that format, and the bytes of every value fill whole words.
TEST_F(MeshTools3DTest, InterleavedValuesReadBackFromEveryFormat) {
    using Format = MeshData3D::Format;
    const MeshData3D mesh = fullVertex();
    int formats = 0;
    for (const auto& [semanticName, semantic] : core::EnumNames<MeshData3D::Semantic>::kNames) {
        for (const auto& [formatName, format] : core::EnumNames<Format>::kNames) {
            SCOPED_TRACE(std::format("The attribute \"{}\" in the format \"{}\".", semanticName, formatName));
            const std::array attributes{MeshTools3D::InterleavedAttribute{.semantic = semantic, .format = format}};
            try {
                static_cast<void>(MeshData3D::getVertexFormat(semantic, format));
            } catch (const std::invalid_argument&) {
                EXPECT_THROW(static_cast<void>(MeshTools3D::interleave(mesh, attributes)), std::invalid_argument);
                continue;
            }

            const MeshTools3D::Interleaved interleaved = MeshTools3D::interleave(mesh, attributes);
            EXPECT_EQ(interleaved.stride % 4, 0U);
            EXPECT_EQ(interleaved.bytes.size(), interleaved.stride);
            MeshData3D read;
            read.readVertices(interleaved.bytes, interleaved.stride, interleaved.streams);

            const float step = format == Format::Byte ? 1.0F / 127.0F : format == Format::Packed ? 1.0F / 511.0F : format == Format::Full ? 0.0F : 1.0F / 1024.0F;
            const std::array<float, 4> expected = mesh.getValue(semantic, 0);
            const std::array<float, 4> actual = read.getValue(semantic, 0);
            for (std::size_t place = 0; place < MeshData3D::getComponentCount(semantic); ++place) {
                EXPECT_NEAR(actual[place], expected[place], semantic == MeshData3D::Semantic::Joints ? 0.0F : step);
            }

            ++formats;
        }
    }

    EXPECT_EQ(formats, 29);
}

TEST_F(MeshTools3DTest, QuantizedWeightsAddUpToOne) {
    const MeshData3D mesh = fullVertex();
    const std::array attributes{MeshTools3D::InterleavedAttribute{.semantic = MeshData3D::Semantic::Weights, .format = MeshData3D::Format::Byte}};
    const MeshTools3D::Interleaved interleaved = MeshTools3D::interleave(mesh, attributes);

    int sum = 0;
    for (const std::byte weight : interleaved.bytes) {
        sum += std::to_integer<int>(weight);
    }
    EXPECT_EQ(sum, 255);
}

TEST_F(MeshTools3DTest, InterleavingRefusesAValuePastItsFormat) {
    MeshData3D mesh = fullVertex();
    mesh.uv0[0].x = 1.5F;
    const std::array attributes{MeshTools3D::InterleavedAttribute{.semantic = MeshData3D::Semantic::Uv0, .format = MeshData3D::Format::Short}};
    try {
        static_cast<void>(MeshTools3D::interleave(mesh, attributes));
        FAIL() << "The value was not refused.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The attribute \"uv0\" of the mesh holds 1.5 at vertex 1, but the format \"short\" holds only numbers from 0 to 1.");
    }
}

// A quad in the middle of a small lightmap spreads its light over the texels around it, as far as the distance, and leaves the ones past it.
TEST_F(MeshTools3DTest, DilationFillsTheTexelsAroundAChart) {
    MeshData3D quad;
    quad.positions = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {1.0F, 1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
    quad.uv1 = {{0.375F, 0.625F}, {0.625F, 0.625F}, {0.625F, 0.375F}, {0.375F, 0.375F}};
    quad.indices = {0, 1, 2, 0, 2, 3};
    std::vector<float> texels(16 * 16 * 4, 0.0F);
    const MeshTools3D::Lightmap lightmap{.width = 16, .height = 16, .texels = texels};
    for (std::size_t row = 6; row < 10; ++row) {
        for (std::size_t column = 6; column < 10; ++column) {
            std::fill_n(texels.begin() + static_cast<std::ptrdiff_t>((row * 16 + column) * 4), 4, 2.0F);
        }
    }

    MeshTools3D::dilateLightmap(quad, lightmap, 2);
    for (std::size_t texel = 0; texel < 256; ++texel) {
        const std::size_t row = texel / 16;
        const std::size_t column = texel % 16;
        const bool reached = row >= 4 && row < 12 && column >= 4 && column < 12;
        EXPECT_FLOAT_EQ(texels[texel * 4], reached ? 2.0F : 0.0F) << "at the column " << column << " of the row " << row;
    }

    quad.uv1.clear();
    EXPECT_THROW(MeshTools3D::dilateLightmap(quad, lightmap, 2), std::invalid_argument);
}

// The charts of a smooth sphere take light of their own, so its seams show until the stitch makes both sides of each seam sample the same light.
TEST_F(MeshTools3DTest, StitchMakesBothSidesOfASeamSampleTheSameLight) {
    const MeshData3D sphere = MeshTools3D::unwrap(Primitives3D::icosphere({.radius = 1.0F, .subdivisions = 2, .tangents = false}), {.resolution = 128}).mesh;
    std::vector<float> texels(128 * 128 * 4);
    math::Random random(5);
    std::ranges::generate(texels, [&random] { return random.nextFloat(); });
    const MeshTools3D::Lightmap lightmap{.width = 128, .height = 128, .texels = texels};

    // The vertices that a chart split share a position, and their places in the lightmap lie on both sides of a seam.
    // clang-format off
    const auto measure = [&sphere, &lightmap] {
        float widest = 0.0F;
        for (std::size_t first = 0; first < sphere.positions.size(); ++first) {
            for (std::size_t second = first + 1; second < sphere.positions.size(); ++second) {
                if (sphere.positions[first] == sphere.positions[second]) {
                    widest = std::max(widest, std::abs(sampleLight(lightmap, sphere.uv1[first]) - sampleLight(lightmap, sphere.uv1[second])));
                }
            }
        }
        return widest;
    };
    // clang-format on

    EXPECT_GT(measure(), 0.3F);
    MeshTools3D::stitchLightmap(sphere, lightmap, {.iterations = 256});
    EXPECT_LT(measure(), 0.05F);
    EXPECT_THROW(MeshTools3D::stitchLightmap(sphere, lightmap, {.iterations = 0}), std::invalid_argument);
}

// Joints and weights beside a mesh bend it as the same ones in its vertices do, and those of another count of vertices are refused.
TEST_F(MeshTools3DTest, PosesAMeshWithTheWeightsBesideIt) {
    MeshData3D bound = twoTriangles();
    std::vector<std::uint16_t> joints;
    std::vector<float> weights;
    for (std::size_t vertex = 0; vertex < bound.getVertexCount(); ++vertex) {
        const float share = static_cast<float>(vertex) / 5.0F;
        bound.joints.push_back({0, 1, 0, 0});
        bound.weights.push_back({1.0F - share, share, 0.0F, 0.0F});
        joints.insert(joints.end(), {0, 1, 0, 0, 0, 0, 0, 0});
        weights.insert(weights.end(), {1.0F - share, share, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F});
    }

    const std::array palette{math::Mat4::identity(), math::Mat4::compose({0.0F, 2.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})};
    const animation3d::SkinWeights3D beside(8, joints, weights, 2);
    const MeshData3D expected = MeshTools3D::pose(bound, {}, palette);
    const MeshData3D posed = MeshTools3D::pose(twoTriangles(), {}, beside, palette);
    EXPECT_NEAR(posed.positions[5].y, 2.0F, 1e-5F);
    for (std::size_t vertex = 0; vertex < bound.getVertexCount(); ++vertex) {
        EXPECT_LT((posed.positions[vertex] - expected.positions[vertex]).getLength(), 1e-5F);
    }

    EXPECT_THROW(static_cast<void>(MeshTools3D::pose(cube(), {}, beside, palette)), std::invalid_argument);
}

// Every triangle keeps its corners and the data of their vertices, and each coordinate falls from 1 at its corner to 0 along the side across from it, while the diagonal of a flat face, which draws no line for an angle above 0, keeps its coordinate at 1.
TEST_F(MeshTools3DTest, GivesTheCornersOfEachTriangleTheirBarycentricCoordinates) {
    MeshData3D mesh = cube();
    MeshData3D::MorphTarget target{.name = "grown"};
    for (std::size_t vertex = 0; vertex < mesh.getVertexCount(); ++vertex) {
        target.positions.push_back({static_cast<float>(vertex), 0.0F, 0.0F});
    }

    mesh.morphTargets.push_back(target);
    for (const float angle : {0.0F, 0.1F}) {
        SCOPED_TRACE(angle);
        const MeshTools3D::WithBarycentrics made = MeshTools3D::addBarycentrics(mesh, {.edgeAngle = angle});
        ASSERT_EQ(made.mesh.barycentrics.size(), made.mesh.getVertexCount());
        ASSERT_EQ(made.mesh.getIndexCount(), mesh.getIndexCount());
        for (std::size_t vertex = 0; vertex < made.sources.size(); ++vertex) {
            EXPECT_EQ(made.mesh.morphTargets[0].positions[vertex], target.positions[made.sources[vertex]]);
        }

        for (std::size_t first = 0; first < mesh.getIndexCount(); first += 3) {
            math::Vec3 sums;
            std::vector<math::Vec3> hidden;
            for (std::size_t corner = first; corner < first + 3; ++corner) {
                const std::uint32_t vertex = made.mesh.getCorner(corner);
                EXPECT_EQ(made.sources[vertex], mesh.getCorner(corner));
                const math::Vec3 coordinates = made.mesh.barycentrics[vertex];
                sums = sums + coordinates;
                if (coordinates.x + coordinates.y + coordinates.z > 1.5F) {
                    hidden.push_back(made.mesh.positions[vertex]);
                }
            }

            const std::multiset<float> counted{sums.x, sums.y, sums.z};
            EXPECT_EQ(counted, angle == 0.0F ? (std::multiset<float>{1.0F, 1.0F, 1.0F}) : (std::multiset<float>{1.0F, 1.0F, 3.0F}));
            ASSERT_EQ(hidden.size(), angle == 0.0F ? 0U : 2U);
            if (hidden.size() == 2) {
                EXPECT_NEAR(math::Vec3::distance(hidden[0], hidden[1]), std::sqrt(2.0F), 1e-5F);
            }
        }
    }
}

// A room whose lamp hangs near a wall is a few thousand times darker at its other end, which one lightmap holds without steps that show.
TEST_F(MeshTools3DTest, AnEncodedLightmapGivesTheLightOfItsDarkestPartBack) {
    const std::vector<float> texels{800.0F, 200.0F, 50.0F, 1.0F, 0.1F, 0.08F, 0.05F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F};
    const graphics::Image image = MeshTools3D::encodeLightmap(3, 1, texels, 800.0F);
    for (int texel = 0; texel < 3; ++texel) {
        const math::Color color = image.getPixel(texel, 0);
        const float scale = std::pow(color.a, 4.0F) * 800.0F;
        const auto first = static_cast<std::size_t>(texel) * 4;
        const float tolerance = texels[first] * 0.005F;
        EXPECT_NEAR(color.r * scale, texels[first], tolerance);
        EXPECT_NEAR(color.g * scale, texels[first + 1], tolerance);
        EXPECT_NEAR(color.b * scale, texels[first + 2], tolerance);
    }
    EXPECT_THROW(static_cast<void>(MeshTools3D::encodeLightmap(3, 1, texels, 0.0F)), std::invalid_argument);
}

} // namespace haylen::graphics3d
