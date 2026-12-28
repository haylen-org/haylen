#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "3d/graphics/LodLevels3D.hpp"
#include "3d/graphics/LodLimit3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"

namespace haylen::graphics3d {

// The rule by which a view picks the level of a mesh, for a mesh of 8000 triangles whose levels halve them.
class LodLevels3DTest : public ::testing::Test {
  protected:
    // The limits of the levels of the mesh with an error for each one.
    [[nodiscard]] static std::vector<LodLimit3D> makeLimits(const std::vector<float>& errors) {
        std::uint32_t triangles = 8000;
        const std::vector<MeshData3D::Submesh> mesh{{.firstIndex = 0, .indexCount = triangles * 3, .material = 0}};
        std::vector<MeshData3D::Lod> lods;
        for (const float error : errors) {
            triangles /= 2;
            lods.push_back({.screenSize = 0.5F / static_cast<float>(lods.size() + 1), .submeshes = {{.firstIndex = 0, .indexCount = triangles * 3, .material = 0}}, .error = error});
        }

        return LodLevels3D::measure(mesh, lods);
    }

    // The level of a mesh that covers a count of pixels of a view, from the finest one on.
    [[nodiscard]] static std::uint32_t pick(const std::vector<LodLimit3D>& limits, float covered, float height, std::uint32_t current = 0, float trianglePixels = 8.0F) {
        return LodLevels3D::pick(limits, {.share = covered / height, .pixels = height, .trianglePixels = trianglePixels}, current);
    }
};

// Each level draws until its triangles cover about 8 pixels, so the mesh of 8000 triangles gives way at 285 pixels across and every level after it at 1.41 times less, in a view of any height.
TEST_F(LodLevels3DTest, KeepsThePixelsOfATriangleAcrossTheLevelsAndTheHeightsOfAView) {
    const std::vector<LodLimit3D> limits = makeLimits({0.0001F, 0.0002F, 0.0004F});
    for (const float height : {540.0F, 1080.0F, 2160.0F}) {
        EXPECT_EQ(pick(limits, 330.0F, height), 0U) << height;
        EXPECT_EQ(pick(limits, 240.0F, height), 1U) << height;
        EXPECT_EQ(pick(limits, 170.0F, height), 2U) << height;
        EXPECT_EQ(pick(limits, 120.0F, height), 3U) << height;
    }

    EXPECT_EQ(pick(limits, 330.0F, 1080.0F, 0, 32.0F), 2U) << "Triangles of four times the area change the levels at twice the size.";
}

// A level whose surface lies a hundredth of the mesh away waits until that is less than a pixel, however small the triangles are.
TEST_F(LodLevels3DTest, WaitsUntilTheErrorOfALevelHidesInAPixel) {
    const std::vector<LodLimit3D> limits = makeLimits({0.0001F, 0.01F});
    EXPECT_EQ(pick(limits, 120.0F, 1080.0F), 1U);
    EXPECT_EQ(pick(limits, 85.0F, 1080.0F), 2U);
}

// The adaptive quality scales the views down and up by small steps, which the margin around a level takes in.
TEST_F(LodLevels3DTest, HoldsALevelThroughASmallChangeOfTheScaleOfTheView) {
    const std::vector<LodLimit3D> limits = makeLimits({0.0001F, 0.0002F});
    const std::uint32_t level = pick(limits, 255.0F, 1080.0F);
    EXPECT_EQ(level, 1U);
    EXPECT_EQ(pick(limits, 255.0F * 1.1F, 1188.0F, level), 1U);
    EXPECT_EQ(pick(limits, 330.0F, 1080.0F, level), 0U);
}

// The levels that an app or a file sets itself change by their share of the view, whatever its pixels are.
TEST_F(LodLevels3DTest, KeepsTheShareOfALevelWithoutAnError) {
    const std::vector<LodLimit3D> limits = makeLimits({0.0F, 0.0F});
    for (const float height : {540.0F, 2160.0F}) {
        EXPECT_EQ(pick(limits, 0.6F * height, height), 0U);
        EXPECT_EQ(pick(limits, 0.4F * height, height), 1U);
        EXPECT_EQ(pick(limits, 0.2F * height, height), 2U);
    }
}

} // namespace haylen::graphics3d
