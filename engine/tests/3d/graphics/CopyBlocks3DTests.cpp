#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <random>
#include <span>
#include <vector>

#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/3d/graphics/CopyBlocks3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

class CopyBlocks3DTest : public ::testing::Test {
  protected:
    static constexpr math::Sphere3D kMesh{.center = {0.0F, 0.5F, 0.0F}, .radius = 0.75F};

    // Copies at random places of a square field of the side, every third of them mirrored.
    [[nodiscard]] Copies3D scatter(std::size_t count, float side) {
        std::uniform_real_distribution<float> place(0.0F, side);
        Copies3D copies;
        for (std::size_t copy = 0; copy < count; ++copy) {
            const float width = copy % 3 == 0 ? -1.0F : 1.0F;
            const float x = place(numbers);
            copies.transforms.push_back(math::Mat4::compose({x, 0.0F, place(numbers)}, math::Quat::identity(), {width, 1.0F, 1.0F}));
        }

        return copies;
    }

    // Every copy that shows lies in one block, inside its sphere, and the mirrored ones follow the others.
    void expectWhole(const Copies3D& copies) const {
        std::vector<int> seen(copies.transforms.size(), 0);
        for (const CopyBlocks3D::Block& block : blocks.getBlocks()) {
            for (const std::uint32_t copy : blocks.getOrder().subspan(block.first, block.count)) {
                ASSERT_LT(copy, seen.size());
                ++seen[copy];
                const math::Sphere3D placed = RenderWorld3D::placeBounds(kMesh, copies.transforms[copy]);
                EXPECT_LE(math::Vec3::distance(placed.center, block.bounds.center) + placed.radius, block.bounds.radius * 1.001F);
                EXPECT_EQ(copies.transforms[copy].getLinear().getDeterminant() < 0.0F, block.first >= blocks.getStraightCount());
            }
        }

        for (std::size_t copy = 0; copy < seen.size(); ++copy) {
            EXPECT_EQ(seen[copy], copies.isVisible(copy) ? 1 : 0) << copy;
        }
    }

    [[nodiscard]] float getMeanRadius() const {
        float sum = 0.0F;
        for (const CopyBlocks3D::Block& block : blocks.getBlocks()) {
            sum += block.bounds.radius;
        }

        return sum / static_cast<float>(blocks.getBlocks().size());
    }

    std::mt19937 numbers{7};
    CopyBlocks3D blocks;
};

// The blocks hold neighbors, so each covers a small part of the field, and their count keeps its bound for the largest batch.
TEST_F(CopyBlocks3DTest, HoldsNeighborsInABoundedCountOfBlocks) {
    for (const std::size_t count : {std::size_t{1}, std::size_t{40}, std::size_t{5000}, Copies3D::kMaxCount}) {
        SCOPED_TRACE(count);
        const Copies3D copies = scatter(count, 100.0F);
        blocks.clear();
        blocks.place(copies, kMesh);
        expectWhole(copies);
        EXPECT_LE(blocks.getBlocks().size(), CopyBlocks3D::kMaxBlocks + 2);
        if (count >= 5000) {
            EXPECT_LT(getMeanRadius(), 20.0F);
        }
    }
}

// Copies that jump to other places in every placement sort seldom and still draw whole, and once they rest, their blocks hold neighbors again.
TEST_F(CopyBlocks3DTest, SortsSeldomWhileTheCopiesScatterAndSettlesOnceTheyRest) {
    blocks.place(scatter(2000, 100.0F), kMesh);
    const std::uint32_t start = blocks.getGeneration();
    Copies3D copies;
    for (int placement = 0; placement < 512; ++placement) {
        copies = scatter(2000, 100.0F);
        blocks.place(copies, kMesh);
    }

    expectWhole(copies);
    EXPECT_LE(blocks.getGeneration() - start, 16U);

    int placements = 0;
    while (blocks.isWaiting() && placements < 100) {
        blocks.place(copies, kMesh);
        ++placements;
    }

    EXPECT_FALSE(blocks.isWaiting());
    EXPECT_LT(getMeanRadius(), 20.0F);
}

// A meadow that shows and hides copies in every placement keeps each of them in one block without a sort for each change, and a block keeps the level of the copies it holds.
TEST_F(CopyBlocks3DTest, FollowsTheCopiesThatShowAndHide) {
    Copies3D copies = scatter(600, 40.0F);
    copies.visible.assign(copies.transforms.size(), 1);
    blocks.place(copies, kMesh);
    blocks.keepLevels(std::vector<std::uint8_t>(blocks.getBlocks().size(), 2));
    for (std::size_t copy = 0; copy < 60; ++copy) {
        copies.visible[copy * 7] ^= 1U;
        copies.visible[copy * 3] ^= 1U;
        blocks.place(copies, kMesh);
        expectWhole(copies);
    }

    const auto kept = std::ranges::count(blocks.getBlocks(), std::uint8_t{2}, &CopyBlocks3D::Block::level);
    EXPECT_GT(static_cast<std::size_t>(kept) * 2, blocks.getBlocks().size());
}

} // namespace haylen::graphics3d
