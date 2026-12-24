#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <vector>

#include "haylen/3d/navigation/SourceGeometry3D.hpp"
#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/math/Ray3D.hpp"

namespace haylen::terrain3d {

// Asks a terrain for heights, normals and ray hits, edits it with brushes and undoes them, and turns it into the shapes of physics and navigation.
class Terrain3DTest : public ::testing::Test {
  protected:
    // A terrain of 17 samples over 16 meters, one meter apart, whose corner lies at the origin.
    [[nodiscard]] static Terrain3D makeTerrain(int layers = 1, int densityMaps = 0) {
        return Terrain3D({.resolution = 17, .size = 16.0F, .height = 10.0F, .position = {}, .chunkCells = 4, .layers = layers, .densityMaps = densityMaps});
    }

    // Raises the terrain as a slope that climbs half a meter for each meter along x.
    static void slope(Terrain3D& terrain) {
        std::vector<float> heights;
        for (int row = 0; row < 17; ++row) {
            for (int column = 0; column < 17; ++column) {
                heights.push_back(0.5F * static_cast<float>(column));
            }
        }

        terrain.setHeights(heights);
    }
};

TEST_F(Terrain3DTest, AnswersTheHeightAndNormalOfASlope) {
    Terrain3D terrain = makeTerrain();
    slope(terrain);
    const std::optional<float> height = terrain.getHeight(3.25F, 7.5F);
    ASSERT_TRUE(height.has_value());
    EXPECT_NEAR(*height, 1.625F, 1e-5F);

    const std::optional<math::Vec3> normal = terrain.getNormal(3.25F, 7.5F);
    ASSERT_TRUE(normal.has_value());
    const math::Vec3 expected = math::Vec3{-0.5F, 1.0F, 0.0F}.getNormalized();
    EXPECT_TRUE(math::Vec3::approximately(*normal, expected));
    EXPECT_FALSE(terrain.getHeight(-0.1F, 3.0F).has_value());
    EXPECT_FALSE(terrain.getHeight(3.0F, 16.5F).has_value());
    EXPECT_NEAR(terrain.getBounds().max.y, 8.0F, 1e-5F);
}

TEST_F(Terrain3DTest, SplitsEachCellAlongTheDiagonalThatPhysicsUses) {
    Terrain3D terrain = makeTerrain();
    terrain.setSample(5, 4, 2.0F);
    const std::optional<float> belowDiagonal = terrain.getHeight(4.75F, 4.25F);
    const std::optional<float> aboveDiagonal = terrain.getHeight(4.25F, 4.75F);
    ASSERT_TRUE(belowDiagonal.has_value());
    ASSERT_TRUE(aboveDiagonal.has_value());
    EXPECT_NEAR(*belowDiagonal, 1.0F, 1e-5F);
    EXPECT_NEAR(*aboveDiagonal, 0.0F, 1e-5F);
}

TEST_F(Terrain3DTest, TakesHeightsOfSixteenBitsAcrossItsHeight) {
    Terrain3D terrain = makeTerrain();
    std::vector<std::uint16_t> samples(17 * 17, 0);
    samples[17 * 2 + 3] = 65535;
    terrain.setHeights(samples);
    EXPECT_FLOAT_EQ(terrain.getSample(3, 2), 10.0F);
    EXPECT_FLOAT_EQ(terrain.getSample(4, 2), 0.0F);
    EXPECT_THROW(terrain.setHeights(std::vector<float>(10, 0.0F)), std::invalid_argument);
}

TEST_F(Terrain3DTest, LeavesOutTheTrianglesAroundAHole) {
    Terrain3D terrain = makeTerrain();
    terrain.setHole(5, 5, true);
    EXPECT_EQ(terrain.getHoleCount(), 1U);
    EXPECT_FALSE(terrain.getHeight(4.75F, 4.25F).has_value());
    EXPECT_FALSE(terrain.getHeight(5.25F, 5.75F).has_value());
    EXPECT_FALSE(terrain.getHeight(4.75F, 5.25F).has_value());
    EXPECT_FALSE(terrain.getHeight(4.25F, 4.75F).has_value());
    EXPECT_TRUE(terrain.getHeight(5.75F, 4.25F).has_value());
    EXPECT_FALSE(terrain.raycast(math::Ray3D::between({4.75F, 3.0F, 4.25F}, {4.75F, -3.0F, 4.25F})).has_value());
    EXPECT_TRUE(terrain.raycast(math::Ray3D::between({5.75F, 3.0F, 4.25F}, {5.75F, -3.0F, 4.25F})).has_value());
}

TEST_F(Terrain3DTest, CastsRaysOntoTheNearestTriangle) {
    Terrain3D terrain = makeTerrain();
    slope(terrain);
    const math::Ray3D down = math::Ray3D::between({6.5F, 20.0F, 2.5F}, {6.5F, -20.0F, 2.5F});
    const std::optional<math::RayHit3D> hit = terrain.raycast(down);
    ASSERT_TRUE(hit.has_value());
    EXPECT_NEAR(hit->point.y, 3.25F, 1e-4F);
    EXPECT_NEAR(hit->distance, 16.75F, 1e-4F);

    // A ray that runs along x toward the slope meets it where the ground reaches its height.
    const std::optional<math::RayHit3D> across = terrain.raycast(math::Ray3D{.origin = {-4.0F, 2.2F, 8.5F}, .direction = math::Vec3::right(), .length = 100.0F});
    ASSERT_TRUE(across.has_value());
    EXPECT_NEAR(across->point.x, 4.4F, 1e-4F);

    EXPECT_FALSE(terrain.raycast(math::Ray3D{.origin = {6.5F, 20.0F, 2.5F}, .direction = {0.0F, -1.0F, 0.0F}, .length = 10.0F}).has_value());
    EXPECT_FALSE(terrain.raycast(math::Ray3D{.origin = {6.5F, 20.0F, 2.5F}, .direction = math::Vec3::up(), .length = 100.0F}).has_value());
}

// The triangles around a sample meet only in it, so no rounding of a ray that aims there may slip between them.
TEST_F(Terrain3DTest, MeetsRaysThatAimAtItsSamples) {
    for (const float steepness : {0.0F, 0.7F}) {
        Terrain3D terrain = makeTerrain();
        for (int row = 0; row < 17; ++row) {
            for (int column = 0; column < 17; ++column) {
                terrain.setSample(column, row, steepness * static_cast<float>((column * 5 + row * 3) % 4));
            }
        }

        for (int row = 1; row < 16; ++row) {
            for (int column = 1; column < 16; ++column) {
                const math::Vec3 sample{static_cast<float>(column), terrain.getSample(column, row), static_cast<float>(row)};
                const math::Vec3 eye{static_cast<float>(row) * 1.3F, 90.0F, 21.0F - static_cast<float>(column)};
                const std::optional<math::RayHit3D> hit = terrain.raycast({.origin = eye, .direction = (sample - eye).getNormalized()});
                ASSERT_TRUE(hit.has_value()) << "Column " << column << " and row " << row;
                EXPECT_LT(math::Vec3::distance(hit->point, sample), 1e-3F);
            }
        }
    }
}

TEST_F(Terrain3DTest, UndoesAndRedoesEveryBrush) {
    Terrain3D terrain = makeTerrain(3, 1);
    const std::vector<float> start(terrain.getHeights().begin(), terrain.getHeights().end());
    Terrain3D::Edit raise;
    terrain.applyBrush({.kind = Terrain3D::BrushKind::Raise, .center = {8.0F, 8.0F}, .radius = 3.0F, .strength = 2.0F, .falloff = 0.5F}, &raise);
    EXPECT_FLOAT_EQ(terrain.getSample(8, 8), 2.0F);
    EXPECT_FLOAT_EQ(terrain.getSample(8, 11), 0.0F);
    EXPECT_GT(terrain.getSample(10, 8), 0.0F);
    EXPECT_LT(terrain.getSample(10, 8), 2.0F);

    const std::vector<float> raised(terrain.getHeights().begin(), terrain.getHeights().end());
    const Terrain3D::Edit redo = terrain.undo(raise);
    EXPECT_EQ(std::vector<float>(terrain.getHeights().begin(), terrain.getHeights().end()), start);
    terrain.undo(redo);
    EXPECT_EQ(std::vector<float>(terrain.getHeights().begin(), terrain.getHeights().end()), raised);

    const float edge = terrain.getSample(10, 8);
    terrain.applyBrush({.kind = Terrain3D::BrushKind::Smooth, .center = {10.0F, 8.0F}, .radius = 0.5F, .strength = 1.0F, .falloff = 0.0F});
    EXPECT_LT(terrain.getSample(10, 8), edge);
    terrain.applyBrush({.kind = Terrain3D::BrushKind::Flatten, .center = {8.0F, 8.0F}, .radius = 6.0F, .strength = 1.0F, .falloff = 0.0F, .target = 1.0F});
    EXPECT_FLOAT_EQ(terrain.getSample(8, 8), 1.0F);
    EXPECT_FLOAT_EQ(terrain.getSample(5, 8), 1.0F);

    const std::uint32_t before = terrain.getRevision();
    Terrain3D::Edit outside{.columns = 1};
    terrain.applyBrush({.kind = Terrain3D::BrushKind::Raise, .center = {100.0F, 100.0F}, .radius = 2.0F}, &outside);
    EXPECT_EQ(outside.columns, 0);
    EXPECT_EQ(terrain.getRevision(), before);
}

TEST_F(Terrain3DTest, CoversTheWholeTerrainWithABrushFarWiderThanIt) {
    Terrain3D terrain = makeTerrain();
    terrain.applyBrush({.kind = Terrain3D::BrushKind::Flatten, .center = {8.0F, 8.0F}, .radius = 1e12F, .strength = 1.0F, .falloff = 0.0F, .target = 3.0F});
    EXPECT_FLOAT_EQ(terrain.getSample(0, 0), 3.0F);
    EXPECT_FLOAT_EQ(terrain.getSample(16, 16), 3.0F);
}

TEST_F(Terrain3DTest, PaintsLayersWhoseWeightsKeepTheirSum) {
    Terrain3D terrain = makeTerrain(3, 1);
    Terrain3D::Edit paint;
    terrain.applyBrush({.kind = Terrain3D::BrushKind::Paint, .center = {4.0F, 4.0F}, .radius = 2.0F, .strength = 0.6F, .falloff = 0.0F, .layer = 1}, &paint);
    terrain.applyBrush({.kind = Terrain3D::BrushKind::Paint, .center = {4.0F, 4.0F}, .radius = 2.0F, .strength = 0.5F, .falloff = 0.0F, .layer = 2});
    for (int row = 0; row < 17; ++row) {
        for (int column = 0; column < 17; ++column) {
            const int sum = terrain.getWeight(0, column, row) + terrain.getWeight(1, column, row) + terrain.getWeight(2, column, row);
            EXPECT_EQ(sum, Terrain3D::kFullWeight);
        }
    }
    EXPECT_GT(terrain.getWeight(2, 4, 4), terrain.getWeight(0, 4, 4));
    EXPECT_GT(terrain.getWeight(1, 4, 4), 0);
    EXPECT_EQ(terrain.getWeight(0, 12, 12), Terrain3D::kFullWeight);

    terrain.applyBrush({.kind = Terrain3D::BrushKind::Density, .center = {4.0F, 4.0F}, .radius = 2.0F, .strength = 1.0F, .falloff = 0.0F, .layer = 0});
    EXPECT_EQ(terrain.getDensity(0, 4, 4), Terrain3D::kFullWeight);
    EXPECT_NEAR(terrain.sampleDensity(0, 4.5F, 4.0F), 1.0F, 1e-5F);
    terrain.applyBrush({.kind = Terrain3D::BrushKind::Density, .center = {4.0F, 4.0F}, .radius = 2.0F, .strength = -1.0F, .falloff = 0.0F, .layer = 0});
    EXPECT_EQ(terrain.getDensity(0, 4, 4), 0);
    EXPECT_NE(paint.weights.size(), 0U);
}

// A brush that a person drags paints a little in each frame, less than one step of a byte, and its strokes add up over many layers as they do over one.
TEST_F(Terrain3DTest, WeakStrokesOfABrushAddUp) {
    Terrain3D terrain = makeTerrain(4, 1);
    const std::vector<std::uint8_t> even(terrain.getWeights().size(), 1);
    terrain.setWeights(even);
    for (int stroke = 0; stroke < 1000; ++stroke) {
        terrain.applyBrush({.kind = Terrain3D::BrushKind::Paint, .center = {8.0F, 8.0F}, .radius = 6.0F, .strength = 0.0007F, .falloff = 0.0F, .layer = 1});
        terrain.applyBrush({.kind = Terrain3D::BrushKind::Density, .center = {8.0F, 8.0F}, .radius = 6.0F, .strength = 0.0007F, .falloff = 0.0F, .layer = 0});
    }

    double painted = 0.0;
    double sparse = 0.0;
    double others = 0.0;
    int samples = 0;
    for (int row = 5; row <= 11; ++row) {
        for (int column = 5; column <= 11; ++column) {
            painted += terrain.getWeight(1, column, row);
            others += terrain.getWeight(0, column, row) - terrain.getWeight(3, column, row);
            sparse += terrain.getDensity(0, column, row);
            ++samples;
        }
    }

    // A thousand strokes that each take 0.0007 of what is missing leave about half of it.
    EXPECT_NEAR(painted / samples, 160.0, 6.0);
    EXPECT_NEAR(sparse / samples, 128.0, 6.0);
    EXPECT_NEAR(others / samples, 0.0, 6.0);
}

TEST_F(Terrain3DTest, CutsAndFillsHolesWithABrush) {
    Terrain3D terrain = makeTerrain();
    Terrain3D::Edit cut;
    terrain.applyBrush({.kind = Terrain3D::BrushKind::Hole, .center = {8.0F, 8.0F}, .radius = 1.0F, .falloff = 0.0F}, &cut);
    EXPECT_TRUE(terrain.isHole(8, 8));
    EXPECT_FALSE(terrain.getHeight(8.2F, 8.1F).has_value());
    EXPECT_GT(terrain.getRange(0, 2, 2).holes, 0U);
    terrain.undo(cut);
    EXPECT_EQ(terrain.getHoleCount(), 0U);
    EXPECT_EQ(terrain.getRange(0, 2, 2).holes, 0U);
}

TEST_F(Terrain3DTest, KeepsTheRangesOfItsChunksUpToDate) {
    Terrain3D terrain = makeTerrain();
    EXPECT_EQ(terrain.getLevelCount(), 3);
    EXPECT_EQ(terrain.getChunksPerSide(0), 4);
    const std::uint32_t before = terrain.getRange(2, 0, 0).revision;
    terrain.setSample(4, 4, 3.0F);
    EXPECT_FLOAT_EQ(terrain.getRange(0, 0, 0).maximum, 3.0F);
    EXPECT_FLOAT_EQ(terrain.getRange(0, 1, 1).maximum, 3.0F);
    EXPECT_FLOAT_EQ(terrain.getRange(0, 2, 2).maximum, 0.0F);
    EXPECT_FLOAT_EQ(terrain.getRange(2, 0, 0).maximum, 3.0F);
    EXPECT_GT(terrain.getRange(2, 0, 0).revision, before);
    EXPECT_EQ(terrain.getRange(0, 3, 3).revision, before);
}

TEST_F(Terrain3DTest, BecomesTheHeightfieldOfPhysicsAndTheGeometryOfNavigation) {
    Terrain3D terrain({.resolution = 9, .size = 16.0F, .height = 10.0F, .position = {-8.0F, 1.0F, -8.0F}, .chunkCells = 4});
    terrain.setSample(2, 3, 4.0F);
    terrain.setHole(6, 6, true);
    const physics3d::CollisionShape3D::HeightField field = terrain.toHeightField();
    EXPECT_EQ(field.sampleCount, 9);
    EXPECT_FLOAT_EQ(field.heights[3 * 9 + 2], 4.0F);
    EXPECT_EQ(field.scale, (math::Vec3{2.0F, 1.0F, 2.0F}));
    EXPECT_EQ(field.offset, (math::Vec3{-8.0F, 1.0F, -8.0F}));
    ASSERT_EQ(field.holes.size(), 1U);
    EXPECT_EQ(field.holes.front(), 6U * 9U + 6U);

    navigation3d::SourceGeometry3D geometry;
    terrain.addTo(geometry);
    EXPECT_EQ(geometry.getTriangleCount(), 8U * 8U * 2U - 6U);
}

TEST_F(Terrain3DTest, RefusesOptionsAndEditsThatDoNotFit) {
    EXPECT_THROW(Terrain3D({.resolution = 100}), std::invalid_argument);
    EXPECT_THROW(Terrain3D({.resolution = 17, .chunkCells = 32}), std::invalid_argument);
    EXPECT_THROW(Terrain3D({.resolution = 17, .size = 0.0F, .chunkCells = 4}), std::invalid_argument);
    EXPECT_THROW(Terrain3D({.resolution = 17, .chunkCells = 4, .layers = 0}), std::invalid_argument);

    Terrain3D terrain = makeTerrain();
    EXPECT_THROW(static_cast<void>(terrain.getSample(17, 0)), std::out_of_range);
    EXPECT_THROW(terrain.setSample(1, 1, std::nanf("")), std::invalid_argument);
    EXPECT_THROW(terrain.applyBrush({.kind = Terrain3D::BrushKind::Paint, .layer = 1}), std::invalid_argument);
    EXPECT_THROW(terrain.applyBrush({.radius = 0.0F}), std::invalid_argument);
    EXPECT_THROW(terrain.undo({.column = 10, .row = 10, .columns = 10, .rows = 1, .heights = std::vector<float>(10, 0.0F)}), std::invalid_argument);

    Terrain3D other = makeTerrain(2, 0);
    Terrain3D::Edit edit;
    other.applyBrush({.center = {4.0F, 4.0F}}, &edit);
    EXPECT_THROW(terrain.undo(edit), std::invalid_argument);
}

} // namespace haylen::terrain3d
