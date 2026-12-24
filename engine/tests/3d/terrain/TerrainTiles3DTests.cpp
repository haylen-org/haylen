#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/TerrainTiles3D.hpp"

namespace haylen::terrain3d {

// Streams tiles around a viewer that moves, places them as they load and checks that their edges meet.
class TerrainTiles3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static TerrainTiles3D::Options makeOptions() {
        return {.tile = {.resolution = 17, .size = 16.0F, .height = 10.0F, .position = {}, .chunkCells = 4}, .loadRadius = 10.0F, .unloadRadius = 20.0F};
    }

    // Places every tile that the streaming wants, each a flat terrain at the height of its column.
    static void placeWanted(TerrainTiles3D& tiles, const TerrainTiles3D::Changes& changes) {
        const std::vector<TerrainTiles3D::Key> wanted = changes.wanted;
        for (const TerrainTiles3D::Key key : wanted) {
            auto terrain = std::make_shared<Terrain3D>(tiles.makeTileOptions(key));
            terrain->setHeights(std::vector<float>(17 * 17, static_cast<float>(key.column)));
            tiles.place(key, std::move(terrain));
        }
    }
};

TEST_F(TerrainTiles3DTest, WantsTheTilesAroundTheViewerNearestFirst) {
    TerrainTiles3D tiles(makeOptions());
    const TerrainTiles3D::Changes& changes = tiles.update({8.0F, 0.0F, 8.0F});
    ASSERT_EQ(changes.wanted.size(), 5U);
    EXPECT_EQ(changes.wanted.front(), (TerrainTiles3D::Key{0, 0}));
    EXPECT_TRUE(changes.released.empty());
    EXPECT_TRUE(tiles.isWanted({1, 0}));
    EXPECT_FALSE(tiles.isWanted({1, 1}));
    EXPECT_TRUE(tiles.update({8.0F, 0.0F, 8.0F}).wanted.empty());
}

TEST_F(TerrainTiles3DTest, LetsGoOfTheTilesFarBehind) {
    TerrainTiles3D tiles(makeOptions());
    placeWanted(tiles, tiles.update({8.0F, 0.0F, 8.0F}));
    EXPECT_EQ(tiles.getTiles().size(), 5U);
    const TerrainTiles3D::Changes& changes = tiles.update({60.0F, 0.0F, 8.0F});
    EXPECT_EQ(changes.released.size(), 5U);
    EXPECT_EQ(tiles.find({0, 0}), nullptr);
    EXPECT_FALSE(changes.wanted.empty());
    EXPECT_EQ(tiles.getTiles().size(), 0U);
}

TEST_F(TerrainTiles3DTest, SharesTheEdgesOfTilesSoTheyMeet) {
    TerrainTiles3D tiles(makeOptions());
    placeWanted(tiles, tiles.update({8.0F, 0.0F, 8.0F}));
    const Terrain3D* west = tiles.find({0, 0});
    const Terrain3D* east = tiles.find({1, 0});
    ASSERT_NE(west, nullptr);
    ASSERT_NE(east, nullptr);
    for (int row = 0; row < 17; ++row) {
        EXPECT_FLOAT_EQ(west->getSample(16, row), east->getSample(0, row));
    }

    const std::optional<float> height = tiles.getHeight(20.0F, 4.0F);
    ASSERT_TRUE(height.has_value());
    EXPECT_FLOAT_EQ(*height, 1.0F);
    const std::optional<math::RayHit3D> hit = tiles.raycast(math::Ray3D::between({20.0F, 10.0F, 4.0F}, {20.0F, -10.0F, 4.0F}));
    ASSERT_TRUE(hit.has_value());
    EXPECT_NEAR(hit->point.y, 1.0F, 1e-4F);
}

// Two tiles that touch at one corner alone load before the tiles between them, which then meet both.
TEST_F(TerrainTiles3DTest, SharesTheCornerOfTilesThatTouchThereAlone) {
    TerrainTiles3D tiles({.tile = makeOptions().tile, .loadRadius = 14.0F, .unloadRadius = 20.0F});
    tiles.update({16.0F, 0.0F, 16.0F});
    float height = 1.0F;
    for (const TerrainTiles3D::Key key : {TerrainTiles3D::Key{0, 0}, TerrainTiles3D::Key{1, 1}, TerrainTiles3D::Key{1, 0}, TerrainTiles3D::Key{0, 1}}) {
        auto terrain = std::make_shared<Terrain3D>(tiles.makeTileOptions(key));
        terrain->setHeights(std::vector<float>(17 * 17, height++));
        tiles.place(key, std::move(terrain));
    }

    for (const TerrainTiles3D::Key key : {TerrainTiles3D::Key{0, 0}, TerrainTiles3D::Key{1, 0}, TerrainTiles3D::Key{0, 1}, TerrainTiles3D::Key{1, 1}}) {
        EXPECT_FLOAT_EQ(tiles.find(key)->getSample(key.column == 0 ? 16 : 0, key.row == 0 ? 16 : 0), 1.0F) << "Column " << key.column << " and row " << key.row;
    }
}

TEST_F(TerrainTiles3DTest, RefusesAViewerFartherThanItsTilesReach) {
    TerrainTiles3D tiles(makeOptions());
    EXPECT_THROW(tiles.update({1e12F, 0.0F, 0.0F}), std::invalid_argument);
    EXPECT_FALSE(tiles.getHeight(1e30F, 0.0F).has_value());
}

// The grid moves with its tiles, and a tile that loads while it moves stands at its place.
TEST_F(TerrainTiles3DTest, MovesWithItsTilesAsItsPositionChanges) {
    TerrainTiles3D tiles(makeOptions());
    placeWanted(tiles, tiles.update({8.0F, 0.0F, 8.0F}));
    const std::vector<TerrainTiles3D::Key> wanted = tiles.update({24.0F, 0.0F, 8.0F}).wanted;
    ASSERT_FALSE(wanted.empty());
    auto late = std::make_shared<Terrain3D>(tiles.makeTileOptions(wanted.front()));

    tiles.setPosition({-64.0F, 2.0F, 0.0F});
    EXPECT_EQ(tiles.getHeight(-64.0F + 20.0F, 4.0F), 3.0F);
    EXPECT_FALSE(tiles.getHeight(20.0F, 4.0F).has_value());

    const Terrain3D& placed = tiles.place(wanted.front(), std::move(late));
    EXPECT_EQ(placed.getOptions().position, tiles.makeTileOptions(wanted.front()).position);
}

TEST_F(TerrainTiles3DTest, RefusesTilesItDoesNotWaitFor) {
    TerrainTiles3D tiles(makeOptions());
    tiles.update({8.0F, 0.0F, 8.0F});
    EXPECT_THROW(tiles.place({5, 5}, std::make_shared<Terrain3D>(tiles.makeTileOptions({5, 5}))), std::invalid_argument);
    EXPECT_THROW(tiles.place({0, 0}, std::make_shared<Terrain3D>(tiles.makeTileOptions({1, 0}))), std::invalid_argument);
    EXPECT_THROW(tiles.place({0, 0}, nullptr), std::invalid_argument);
    EXPECT_THROW(TerrainTiles3D({.tile = makeOptions().tile, .loadRadius = 30.0F, .unloadRadius = 10.0F}), std::invalid_argument);
    EXPECT_THROW(TerrainTiles3D({.tile = makeOptions().tile, .loadRadius = 10.0F, .unloadRadius = 10000.0F}), std::invalid_argument);
}

} // namespace haylen::terrain3d
