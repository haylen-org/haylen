#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "3d/graphics/TraceScene3D.hpp"
#include "3d/graphics/VoxelBlocks3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/DVec3.hpp"

namespace haylen::graphics3d {

// Plans the blocks of a volume of voxels over a floor with crates, among which a crowd walks.
class VoxelBlocks3DTest : public ::testing::Test {
  protected:
    static constexpr int kCrates = 40;
    static constexpr int kWalkers = 16;
    static constexpr int kBudget = 128;
    static constexpr int kMostFrames = 120;

    [[nodiscard]] static std::vector<TraceScene3D::Surface> makeSurfaces(int frame) {
        std::vector<TraceScene3D::Surface> surfaces;
        surfaces.push_back({.box = {{-30.0F, -0.1F, -30.0F}, {30.0F, 0.0F, 30.0F}}, .digest = 1});
        for (int index = 0; index < kCrates; ++index) {
            const float x = static_cast<float>(index % 8) * 6.0F - 24.0F;
            const float z = static_cast<float>(index / 8) * 6.0F - 15.0F;
            surfaces.push_back({.box = {{x, 0.0F, z}, {x + 2.0F, 2.0F, z + 2.0F}}, .digest = 100 + static_cast<std::uint64_t>(index)});
        }

        for (int index = 0; index < kWalkers; ++index) {
            const float x = static_cast<float>(index % 8) * 2.5F - 9.0F + 0.002F * static_cast<float>(frame);
            const float z = static_cast<float>(index / 8) * 2.5F - 8.0F;
            surfaces.push_back({.box = {{x, 0.0F, z}, {x + 0.6F, 1.8F, z + 0.6F}}, .digest = 1000 + static_cast<std::uint64_t>(frame * kWalkers + index)});
        }
        return surfaces;
    }
};

TEST_F(VoxelBlocks3DTest, ShowsItsLightWhileSurfacesMoveInEveryFrame) {
    VoxelBlocks3D blocks(0.25F, 96);
    int frame = 0;
    while (!blocks.isComplete() && frame < kMostFrames) {
        ++frame;
        const std::vector<TraceScene3D::Surface> surfaces = makeSurfaces(frame);
        blocks.follow({0.0F, 1.7F, 0.0F});
        blocks.plan({.surfaces = surfaces, .origin = {}, .listKey = static_cast<std::uint64_t>(frame), .textureKey = 1, .lightKey = 1}, kBudget);
    }
    EXPECT_TRUE(blocks.isComplete());
}

} // namespace haylen::graphics3d
