#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>
#include <vector>

#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/TerrainScatter3D.hpp"

namespace haylen::terrain3d {

// Places instances by density maps and checks that every region and every run places the same ones.
class TerrainScatter3DTest : public ::testing::Test {
  protected:
    // A terrain of 33 samples over 32 meters whose density map is full on the half of the smallest x.
    [[nodiscard]] static Terrain3D makeMeadow() {
        Terrain3D terrain({.resolution = 33, .size = 32.0F, .height = 10.0F, .position = {}, .chunkCells = 8, .layers = 1, .densityMaps = 1});
        for (int row = 0; row < 33; ++row) {
            for (int column = 0; column <= 16; ++column) {
                terrain.setDensity(0, column, row, Terrain3D::kFullWeight);
            }
        }

        return terrain;
    }
};

TEST_F(TerrainScatter3DTest, PlacesTheSameInstancesInEveryRegionAndRun) {
    const Terrain3D terrain = makeMeadow();
    std::vector<TerrainScatter3D::Instance> whole;
    TerrainScatter3D::scatter(terrain, {.map = 0, .spacing = 2.0F, .seed = 7, .region = {}, .minScale = 0.5F, .maxScale = 1.5F}, whole);
    ASSERT_FALSE(whole.empty());
    for (const TerrainScatter3D::Instance& instance : whole) {
        EXPECT_LE(instance.position.x, 17.0F);
        EXPECT_GE(instance.scale, 0.5F);
        EXPECT_LE(instance.scale, 1.5F);
    }

    std::vector<TerrainScatter3D::Instance> again;
    TerrainScatter3D::scatter(terrain, {.map = 0, .spacing = 2.0F, .seed = 7, .region = {}, .minScale = 0.5F, .maxScale = 1.5F}, again);
    ASSERT_EQ(again.size(), whole.size());
    EXPECT_EQ(again.front().position, whole.front().position);

    std::vector<TerrainScatter3D::Instance> corner;
    TerrainScatter3D::scatter(terrain, {.map = 0, .spacing = 2.0F, .seed = 7, .region = math::Box3D{{0.0F, -1.0F, 0.0F}, {8.0F, 1.0F, 8.0F}}, .minScale = 0.5F, .maxScale = 1.5F}, corner);
    std::size_t inCorner = 0;
    for (const TerrainScatter3D::Instance& instance : whole) {
        inCorner += instance.position.x <= 8.0F && instance.position.z <= 8.0F ? 1U : 0U;
    }
    EXPECT_EQ(corner.size(), inCorner);

    std::vector<TerrainScatter3D::Instance> other;
    TerrainScatter3D::scatter(terrain, {.map = 0, .spacing = 2.0F, .seed = 8}, other);
    EXPECT_NE(other.front().position, whole.front().position);
}

TEST_F(TerrainScatter3DTest, KeepsOffSlopesThatAreTooSteep) {
    Terrain3D terrain = makeMeadow();
    std::vector<float> heights;
    for (int row = 0; row < 33; ++row) {
        for (int column = 0; column < 33; ++column) {
            heights.push_back(2.0F * static_cast<float>(column));
        }
    }
    terrain.setHeights(heights);

    std::vector<TerrainScatter3D::Instance> instances;
    TerrainScatter3D::scatter(terrain, {.map = 0, .spacing = 2.0F, .maxSlope = 0.5F}, instances);
    EXPECT_TRUE(instances.empty());
    TerrainScatter3D::scatter(terrain, {.map = 0, .spacing = 2.0F, .maxSlope = 1.2F, .alignToNormal = true}, instances);
    ASSERT_FALSE(instances.empty());
    const math::Vec3 up = instances.front().rotation.rotate(math::Vec3::up());
    EXPECT_TRUE(math::Vec3::approximately(up, math::Vec3{-2.0F, 1.0F, 0.0F}.getNormalized(), 1e-4F));
}

TEST_F(TerrainScatter3DTest, RefusesOptionsThatDoNotFit) {
    const Terrain3D terrain = makeMeadow();
    std::vector<TerrainScatter3D::Instance> instances;
    EXPECT_THROW(TerrainScatter3D::scatter(terrain, {.map = 1}, instances), std::invalid_argument);
    EXPECT_THROW(TerrainScatter3D::scatter(terrain, {.spacing = 0.0F}, instances), std::invalid_argument);
    EXPECT_THROW(TerrainScatter3D::scatter(terrain, {.minScale = 2.0F, .maxScale = 1.0F}, instances), std::invalid_argument);
    EXPECT_THROW(TerrainScatter3D::scatter(terrain, {.spacing = 0.001F}, instances), std::invalid_argument);
    EXPECT_THROW(TerrainScatter3D::scatter(terrain, {.spacing = 1e-30F}, instances), std::invalid_argument);
}

} // namespace haylen::terrain3d
