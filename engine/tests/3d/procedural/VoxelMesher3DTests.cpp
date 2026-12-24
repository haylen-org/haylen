#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/3d/procedural/VoxelMesher3D.hpp"
#include "haylen/3d/procedural/VoxelVolume3D.hpp"

namespace haylen::procedural3d {

// Checks the meshes of block worlds and what a game asks of the world between them.
class VoxelMesher3DTest : public ::testing::Test {
  protected:
    static constexpr VoxelVolume3D::Block kStone = 1;
    static constexpr VoxelVolume3D::Block kGrass = 2;
    static constexpr VoxelVolume3D::Block kWater = 3;
    static constexpr std::array<VoxelMesher3D::Kind, 3> kKinds{{{0, 0, 0}, {1, 2, 0}, {.top = 3, .side = 3, .bottom = 3, .isTransparent = true}}};

    [[nodiscard]] static float measureArea(const Geometry3D& geometry, std::size_t first, std::size_t count) {
        float area = 0.0F;
        for (std::size_t corner = first; corner < first + count; corner += 3) {
            const math::Vec3 start = geometry.positions[geometry.indices[corner]];
            const math::Vec3 face = math::Vec3::cross(geometry.positions[geometry.indices[corner + 1]] - start, geometry.positions[geometry.indices[corner + 2]] - start);
            EXPECT_GT(math::Vec3::dot(face, geometry.normals[geometry.indices[corner]]), 0.0F);
            area += face.getLength() * 0.5F;
        }

        return area;
    }
};

// A field of two chunks shows one rectangle for each open side of a chunk, no face between the chunks, a material for each look, and water that hides only its own faces.
TEST_F(VoxelMesher3DTest, DrawsOnlyWhatShowsInAsFewRectanglesAsItsLooksAllow) {
    VoxelVolume3D volume({.voxelSize = 0.5F, .chunkSize = 8});
    volume.fill({0, 0, 0}, {15, 3, 7}, kStone);
    volume.fill({0, 4, 0}, {15, 4, 7}, kGrass);
    const Geometry3D land = VoxelMesher3D::build(volume.copySection({0, 0, 0}), {.kinds = kKinds});
    ASSERT_EQ(land.groups.size(), 3U);
    EXPECT_FLOAT_EQ(measureArea(land, land.groups[1].firstIndex, land.groups[1].indexCount), 16.0F);
    EXPECT_FLOAT_EQ(measureArea(land, land.groups[2].firstIndex, land.groups[2].indexCount), 3.0F * 4.0F * 0.5F);
    EXPECT_EQ(land.positions.size(), 4U * (1 + 3 + 3 + 1));

    // One block in the pond hides nothing of the water around it but takes six faces out of it.
    volume.fill({0, 5, 0}, {7, 6, 7}, kWater);
    volume.setBlock({3, 5, 3}, kStone);
    const Geometry3D pond = VoxelMesher3D::build(volume.copySection({0, 0, 0}), {.kinds = kKinds, .occlusion = 0.0F, .isMerged = false});
    const Geometry3D::Group& water = pond.groups.back();
    ASSERT_EQ(water.material, 3U);
    EXPECT_FLOAT_EQ(measureArea(pond, water.firstIndex, water.indexCount), 16.0F + 4.0F * 4.0F);
}

// Every step of a stair that a player can see darkens where it meets the next one.
TEST_F(VoxelMesher3DTest, DarkensTheCornersWhereBlocksMeet) {
    VoxelVolume3D volume({});
    volume.fill({0, 0, 0}, {15, 0, 15}, kStone);
    volume.setBlock({8, 1, 8}, kStone);
    const Geometry3D geometry = VoxelMesher3D::build(volume.copySection({}), {.kinds = kKinds, .occlusion = 0.6F});
    const std::array<std::pair<math::Vec3, float>, 3> corners{{{{8.0F, 1.0F, 8.0F}, 0.8F}, {{9.0F, 1.0F, 8.0F}, 0.8F}, {{0.0F, 1.0F, 0.0F}, 1.0F}}};
    for (const auto& [place, light] : corners) {
        float darkest = 1.0F;
        for (std::size_t vertex = 0; vertex < geometry.positions.size(); ++vertex) {
            const bool isHere = geometry.positions[vertex] == place && geometry.normals[vertex].y > 0.5F;
            darkest = isHere ? std::min(darkest, geometry.colors[vertex].r) : darkest;
        }
        EXPECT_FLOAT_EQ(darkest, light);
    }
}

// A game digs the block under the pointer, places one in front of it and builds again only the chunks that changed.
TEST_F(VoxelMesher3DTest, DiggingTellsWhichChunksToBuildAgain) {
    VoxelVolume3D volume({});
    const std::array<float, 4> heights{3.0F, 3.0F, 3.0F, 5.0F};
    const std::array<VoxelVolume3D::Layer, 2> layers{{{kGrass, 1}, {kStone, 1}}};
    volume.fillGround({.x = -1, .z = -1, .width = 2, .depth = 2, .bottom = -2, .heights = heights, .layers = layers});
    EXPECT_EQ(volume.takeChanges().size(), 8U);
    EXPECT_EQ(volume.getBlock({0, 4, 0}), kGrass);
    EXPECT_EQ(volume.getBlock({-1, 2, -1}), kGrass);
    EXPECT_EQ(volume.getBlock({-1, 1, -1}), kStone);

    const std::optional<VoxelVolume3D::Hit> hit = volume.raycast({{-0.5F, 20.0F, -0.5F}, {0.0F, -1.0F, 0.0F}});
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->cell, (spatial3d::Cell3D{-1, 2, -1}));
    EXPECT_FLOAT_EQ(hit->distance, 17.0F);
    volume.setBlock(hit->cell, VoxelVolume3D::kAir);
    EXPECT_EQ(volume.takeChanges().size(), 4U);
    volume.setBlock({5, 40, 5}, kStone);
    EXPECT_EQ(volume.takeChanges(), (std::vector<spatial3d::Cell3D>{{0, 2, 0}}));
}

// A camera far out in space still points at a block at once, and the ray stops once it left the world.
TEST_F(VoxelMesher3DTest, ARayFromFarAwayHitsTheWorld) {
    VoxelVolume3D volume({.voxelSize = 0.5F, .origin = {0.0F, 10.0F, 0.0F}});
    volume.fill({0, 0, 0}, {40, 0, 40}, kStone);
    volume.setBlock({3, 60, 3}, kGrass);
    volume.setBlock({3, 60, 3}, VoxelVolume3D::kAir);
    const std::optional<VoxelVolume3D::Hit> hit = volume.raycast({{1.6F, 1e12F, 1.6F}, {0.0F, -1.0F, 0.0F}});
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->cell, (spatial3d::Cell3D{3, 0, 3}));
    EXPECT_EQ(hit->normal, (math::Vec3{0.0F, 1.0F, 0.0F}));
    EXPECT_FLOAT_EQ(hit->point.y, 10.5F);
    EXPECT_FLOAT_EQ(hit->distance, 1e12F);
    EXPECT_FALSE(volume.raycast({{1.6F, 1e12F, 1.6F}, {0.0F, 1.0F, 0.0F}}).has_value());
    EXPECT_FALSE(volume.raycast({{1.6F, 20.0F, 1.6F}, {0.0F, -1.0F, 0.0F}, 9.0F}).has_value());
}

// The player builds while a job grows the world, and keeps what was built.
TEST_F(VoxelMesher3DTest, AJobFillsTheWorldAroundWhatThePlayerBuilt) {
    VoxelVolume3D volume({});
    volume.fill({0, 0, 0}, {20, 3, 20}, kStone);
    const VoxelVolume3D::Veins veins{.low = {0, 0, 0}, .high = {20, 3, 20}, .block = kGrass, .level = -1.5F};
    const VoxelVolume3D copy = volume.copyFor(veins);
    VoxelVolume3D filled = copy;
    filled.fillVeins(veins);
    volume.setBlock({2, 3, 2}, VoxelVolume3D::kAir);
    static_cast<void>(volume.takeChanges());

    volume.merge(copy, std::move(filled));
    EXPECT_EQ(volume.getBlock({2, 3, 2}), VoxelVolume3D::kAir);
    EXPECT_EQ(volume.getBlock({3, 3, 2}), kGrass);
    EXPECT_EQ(volume.getBlock({20, 0, 20}), kGrass);
    EXPECT_EQ(volume.takeChanges().size(), 4U);
}

} // namespace haylen::procedural3d
