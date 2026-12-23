#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <optional>
#include <vector>

#include "3d/graphics/ProbeTiles3D.hpp"

namespace haylen::graphics3d {

// Blocks of mixed sides fill the pages without touching each other, and the room of those that left serves new ones, of another side once a whole shelf is free.
TEST(ProbeTiles3DTest, KeepsBlocksApartAndServesTheRoomOfThoseThatLeft) {
    constexpr int kWidth = 512;
    constexpr int kHeight = 256;
    ProbeTiles3D tiles(kWidth, kHeight, 2);
    EXPECT_EQ(tiles.getLargestSide(), 256);
    EXPECT_FALSE(tiles.take(512).has_value());

    std::vector<ProbeTiles3D::Tile> held;
    for (const int side : {128, 32, 64, 32, 256, 128, 64}) {
        const std::optional<ProbeTiles3D::Tile> tile = tiles.take(side);
        ASSERT_TRUE(tile.has_value()) << side;
        EXPECT_LE(tile->x + side + side / 2, kWidth) << side;
        EXPECT_LE(tile->y + side, kHeight) << side;
        for (const ProbeTiles3D::Tile& other : held) {
            const bool apart = tile->page != other.page || tile->x + side + side / 2 <= other.x || other.x + other.side + other.side / 2 <= tile->x || tile->y + side <= other.y || other.y + other.side <= tile->y;
            EXPECT_TRUE(apart) << side << " over " << other.side;
        }

        held.push_back(*tile);
    }

    EXPECT_EQ(tiles.getPageCount(), 2);
    EXPECT_FALSE(tiles.take(256).has_value());

    // The page of the block of 256 holds nothing else, so the block that takes its place may be of any side, and the pages end at the last block.
    const auto large = std::ranges::find(held, 256, &ProbeTiles3D::Tile::side);
    tiles.release(*large);
    EXPECT_EQ(tiles.getPageCount(), 1);
    EXPECT_EQ(tiles.take(256), *large);
}

} // namespace haylen::graphics3d
