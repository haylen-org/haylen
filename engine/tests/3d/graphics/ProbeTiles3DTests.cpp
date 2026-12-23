#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "3d/graphics/ProbeTiles3D.hpp"

namespace haylen::graphics3d {

// Blocks of mixed sizes fill the pages without touching each other, and the room of those that left serves new ones, of another size once a whole shelf is free.
TEST(ProbeTiles3DTest, KeepsBlocksApartAndServesTheRoomOfThoseThatLeft) {
    constexpr int kWidth = 512;
    constexpr int kHeight = 256;
    ProbeTiles3D tiles(kWidth, kHeight, 2);
    EXPECT_FALSE(tiles.take(kWidth + 1, 8).has_value());

    std::vector<ProbeTiles3D::Tile> held;
    for (const auto& [width, height] : {std::array{192, 128}, std::array{42, 30}, std::array{96, 64}, std::array{42, 30}, std::array{384, 256}, std::array{192, 128}, std::array{96, 64}}) {
        const std::optional<ProbeTiles3D::Tile> tile = tiles.take(width, height);
        ASSERT_TRUE(tile.has_value()) << width;
        EXPECT_LE(tile->x + width, kWidth) << width;
        EXPECT_LE(tile->y + height, kHeight) << width;
        for (const ProbeTiles3D::Tile& other : held) {
            const bool apart = tile->page != other.page || tile->x + width <= other.x || other.x + other.width <= tile->x || tile->y + height <= other.y || other.y + other.height <= tile->y;
            EXPECT_TRUE(apart) << width << " over " << other.width;
        }

        held.push_back(*tile);
    }

    EXPECT_EQ(tiles.getPageCount(), 2);
    EXPECT_FALSE(tiles.take(384, 256).has_value());

    // The page of the largest block holds nothing else, so the block that takes its place may be of any size, and the pages end at the last block.
    const auto large = std::ranges::find(held, 384, &ProbeTiles3D::Tile::width);
    tiles.release(*large);
    EXPECT_EQ(tiles.getPageCount(), 1);
    EXPECT_TRUE(tiles.take(384, 256).has_value());
}

// A full page serves a new block with the room of the block that no view used for longest, and never with that of one in use.
TEST(ProbeTiles3DTest, TakesTheRoomOfTheBlockUnusedForLongest) {
    ProbeTiles3D tiles(256, 128, 1);
    const std::optional<ProbeTiles3D::Tile> first = tiles.take(128, 128);
    const std::optional<ProbeTiles3D::Tile> second = tiles.take(128, 128);
    ASSERT_TRUE(first && second);
    EXPECT_FALSE(tiles.take(128, 128).has_value());

    tiles.beginFrame(4);
    EXPECT_TRUE(tiles.use(*first));
    tiles.beginFrame(5);
    EXPECT_TRUE(tiles.take(128, 128).has_value());
    EXPECT_FALSE(tiles.use(*second));
    EXPECT_TRUE(tiles.use(*first));
}

// A block grows into the room of its own shelf once the rest of the page is free. A block that finds no larger place stays where it is, and whoever waits for a block to leave does not try again.
TEST(ProbeTiles3DTest, ResizesABlockOnlyWhereItFindsRoom) {
    ProbeTiles3D tiles(256, 128, 1);
    const std::optional<ProbeTiles3D::Tile> grown = tiles.take(96, 64);
    const std::optional<ProbeTiles3D::Tile> other = tiles.take(192, 64);
    ASSERT_TRUE(grown && other);

    const std::uint64_t vacancies = tiles.getVacancies();
    EXPECT_FALSE(tiles.resize(*grown, 192, 128).has_value());
    EXPECT_EQ(tiles.getVacancies(), vacancies);
    EXPECT_TRUE(tiles.use(*grown));
    EXPECT_TRUE(tiles.use(*other));

    tiles.release(*other);
    EXPECT_TRUE(tiles.resize(*grown, 192, 128).has_value());
}

} // namespace haylen::graphics3d
