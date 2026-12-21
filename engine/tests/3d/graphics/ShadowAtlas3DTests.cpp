#include <gtest/gtest.h>

#include <optional>
#include <vector>

#include "3d/graphics/ShadowAtlas3D.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

class ShadowAtlas3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static bool overlap(const math::Rect2D& first, const math::Rect2D& second) noexcept {
        return first.x < second.x + second.width && second.x < first.x + first.width && first.y < second.y + second.height && second.y < first.y + first.height;
    }

    ShadowAtlas3D atlas{2048, 0, 2048, 64};
};

// Tiles of mixed sides fill the region without overlapping, inside its place in the atlas, until no square of the side is left.
TEST_F(ShadowAtlas3DTest, FillsTheRegionWithTilesThatNeverOverlap) {
    std::vector<math::Rect2D> tiles;
    for (const int size : {1024, 512, 512, 256, 1024, 64, 128, 512}) {
        const std::optional<math::Rect2D> tile = atlas.allocate(size);
        ASSERT_TRUE(tile.has_value());
        EXPECT_EQ(tile->width, static_cast<float>(size));
        EXPECT_GE(tile->x, 2048.0F);
        EXPECT_LE(tile->x + tile->width, 4096.0F);
        EXPECT_LE(tile->y + tile->height, 2048.0F);
        for (const math::Rect2D& other : tiles) {
            EXPECT_FALSE(overlap(*tile, other));
        }

        tiles.push_back(*tile);
    }

    EXPECT_TRUE(atlas.allocate(1024).has_value());
    EXPECT_FALSE(atlas.allocate(1024).has_value());
    EXPECT_TRUE(atlas.allocate(64).has_value());
}

// A small tile goes into a square that is already split before it splits a free one, so the large squares stay whole for the large tiles.
TEST_F(ShadowAtlas3DTest, FillsSplitSquaresBeforeItSplitsAFreeOne) {
    const std::optional<math::Rect2D> first = atlas.allocate(256);
    ASSERT_TRUE(first.has_value());
    for (int index = 0; index < 15; ++index) {
        ASSERT_TRUE(atlas.allocate(256).has_value());
    }

    EXPECT_TRUE(atlas.allocate(1024).has_value());
    EXPECT_TRUE(atlas.allocate(1024).has_value());
    EXPECT_TRUE(atlas.allocate(1024).has_value());
    EXPECT_FALSE(atlas.allocate(64).has_value());
}

// Released tiles join their free neighbors back into the square they made, which a larger tile then takes, and a cleared atlas holds the whole region again.
TEST_F(ShadowAtlas3DTest, JoinsReleasedTilesBackIntoLargerSquares) {
    std::vector<math::Rect2D> tiles;
    for (int index = 0; index < 4; ++index) {
        const std::optional<math::Rect2D> tile = atlas.allocate(1024);
        ASSERT_TRUE(tile.has_value());
        tiles.push_back(*tile);
    }

    EXPECT_FALSE(atlas.allocate(64).has_value());
    atlas.release(tiles[1]);
    const std::optional<math::Rect2D> small = atlas.allocate(512);
    ASSERT_TRUE(small.has_value());
    atlas.release(*small);
    EXPECT_EQ(atlas.allocate(1024), tiles[1]);

    atlas.clear();
    EXPECT_TRUE(atlas.allocate(2048).has_value());
}

// The region refuses a side larger than itself or smaller than its smallest tile.
TEST_F(ShadowAtlas3DTest, RefusesSidesOutsideItsRange) {
    EXPECT_FALSE(atlas.allocate(4096).has_value());
    EXPECT_FALSE(atlas.allocate(32).has_value());
    EXPECT_EQ(atlas.getSide(), 2048);
    EXPECT_EQ(atlas.getMinSize(), 64);
}

} // namespace haylen::graphics3d
