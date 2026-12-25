#include "graphics/TextureTiles.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics {

class TextureTilesTest : public ::testing::Test {
  protected:
    struct Shape {
        gpu::Device::TileLayout layout{};
        int width = 0;
        int height = 0;
    };

    // Whether the tile that holds a texel of a level is there, for a place past an edge the one on the other side.
    [[nodiscard]] static bool holdsTexel(const TextureTiles& tiles, const Shape& shape, int level, float x, float y) {
        const int width = std::max(shape.width >> level, 1);
        const int height = std::max(shape.height >> level, 1);
        const int column = (static_cast<int>(std::floor(x)) % width + width) % width / shape.layout.tileWidth;
        const int row = (static_cast<int>(std::floor(y)) % height + height) % height / shape.layout.tileHeight;
        for (std::size_t index = 0; index < tiles.getCount(); ++index) {
            const TextureTiles::Tile tile = tiles.getTile(index);
            if (tile.level == level && tile.column == column && tile.row == row) {
                return tiles.isHeld(index);
            }
        }

        return level >= shape.layout.tailLevel;
    }

    // The level that a program reads from the table for texture coordinates.
    [[nodiscard]] static int readLevel(const TextureTiles& tiles, float u, float v) {
        const TextureTiles::Grid& grid = tiles.getGrid();
        const auto column = static_cast<int>((u - std::floor(u)) * grid.width);
        const auto row = static_cast<int>((v - std::floor(v)) * grid.height);
        const int cell = row * grid.columns + column;
        const std::uint32_t word = tiles.getTable()[static_cast<std::size_t>(cell / TextureTiles::kWordCells)];
        return static_cast<int>(word >> (cell % TextureTiles::kWordCells * 4) & 0xFU);
    }

    // A square texture, a wide one, one whose sides cut their tiles in every level, and one in blocks of 5 by 5 pixels.
    static inline const std::vector<Shape> kShapes{
        {{.tileWidth = 256, .tileHeight = 256, .tailLevel = 4, .tailTiles = 1}, 4096, 4096},
        {{.tileWidth = 512, .tileHeight = 256, .tailLevel = 3, .tailTiles = 1}, 8192, 2048},
        {{.tileWidth = 256, .tileHeight = 256, .tailLevel = 3, .tailTiles = 1}, 3000, 2100},
        {{.tileWidth = 320, .tileHeight = 320, .tailLevel = 3, .tailTiles = 1}, 2560, 2560},
    };

    math::Random random{7};
};

// Lookups of 16 samples one pixel apart read up to 8 pixels around their place, in the level that the table names and in each smaller one, and no such pixel may lie in a tile that is not there.
TEST_F(TextureTilesTest, NamesNoLevelWhoseLookupsReachATileThatIsNotThere) {
    for (const Shape& shape : kShapes) {
        TextureTiles tiles(shape.layout, shape.width, shape.height);
        for (int step = 0; step < 10; ++step) {
            for (std::size_t index = 0; index < tiles.getCount(); ++index) {
                tiles.setHeld(index, random.nextFloat() < 0.93F);
            }

            for (int lookup = 0; lookup < 50; ++lookup) {
                const float u = random.nextFloat() * 3.0F - 1.0F;
                const float v = random.nextFloat() * 3.0F - 1.0F;
                for (int level = readLevel(tiles, u, v); level < shape.layout.tailLevel; ++level) {
                    const float x = (u - std::floor(u)) * static_cast<float>(shape.width >> level);
                    const float y = (v - std::floor(v)) * static_cast<float>(shape.height >> level);
                    for (const float across : {-8.5F, 0.0F, 8.5F}) {
                        for (const float down : {-8.5F, 0.0F, 8.5F}) {
                            ASSERT_TRUE(holdsTexel(tiles, shape, level, x + across, y + down)) << shape.width << " by " << shape.height << ", level " << level << " at " << u << ", " << v;
                        }
                    }
                }
            }
        }
    }
}

// Once the tiles that a surface asked for arrived, every place of it draws at the level that it covers on the screen, while the tiles of the rest of the texture stay out.
TEST_F(TextureTilesTest, ShowsASurfaceSharpOnceTheTilesThatItAskedForAreThere) {
    std::uint64_t frame = 0;
    for (const Shape& shape : kShapes) {
        for (int step = 0; step < 100; ++step) {
            TextureTiles tiles(shape.layout, shape.width, shape.height);
            const math::Rect2D region{random.nextFloat() * 8.0F - 4.0F, random.nextFloat() * 8.0F - 4.0F, random.nextFloat() * 0.2F, random.nextFloat() * 0.2F};
            const int level = step % (shape.layout.tailLevel + 1);
            tiles.ask(region, static_cast<float>(std::max(shape.width, shape.height)) / std::exp2(static_cast<float>(level) + 0.5F));
            ASSERT_TRUE(tiles.takeAsks(++frame));

            std::size_t count = 0;
            for (std::size_t index = 0; index < tiles.getCount(); ++index) {
                if (tiles.getSeen(index) == frame) {
                    tiles.setHeld(index, true);
                    ++count;
                }
            }

            EXPECT_LT(count, tiles.getCount());
            for (int lookup = 0; lookup < 50; ++lookup) {
                const float u = region.x + region.width * random.nextFloat();
                const float v = region.y + region.height * random.nextFloat();
                ASSERT_LE(readLevel(tiles, u, v), level) << shape.width << " by " << shape.height << " at " << u << ", " << v;
            }
        }
    }
}

} // namespace haylen::graphics
