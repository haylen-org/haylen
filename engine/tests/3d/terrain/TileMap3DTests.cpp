#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/navigation/SourceGeometry3D.hpp"
#include "haylen/3d/procedural/TileGrid3D.hpp"
#include "haylen/3d/spatial/Cell3D.hpp"
#include "haylen/3d/terrain/TileMap3D.hpp"
#include "haylen/3d/terrain/TileOrientation3D.hpp"
#include "haylen/3d/terrain/Tileset3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::terrain3d {

// Lays tiles without a mesh into maps, whose cells, orientations, rays, files and walkable triangles need no GPU.
class TileMap3DTest : public ::testing::Test {
  protected:
    using Direction = TileOrientation3D::Direction;

    [[nodiscard]] static std::shared_ptr<Tileset3D> makeTileset(std::initializer_list<const char*> names) {
        auto tileset = std::make_shared<Tileset3D>();
        for (const char* name : names) {
            static_cast<void>(tileset->addTile({.name = name}));
        }

        return tileset;
    }

    // A triangle that faces up on the floor of its cell.
    [[nodiscard]] static std::shared_ptr<const graphics3d::MeshData3D> makeFloor() {
        auto mesh = std::make_shared<graphics3d::MeshData3D>();
        mesh->positions = {{-0.5F, 0.0F, -0.5F}, {-0.5F, 0.0F, 0.5F}, {0.5F, 0.0F, 0.5F}};
        mesh->indices = {0, 1, 2};
        mesh->recomputeBounds();
        return mesh;
    }

    std::shared_ptr<Tileset3D> tileset = makeTileset({"floor", "wall", "stairs"});
    TileMap3D map{tileset, {2.0F, 3.0F, 4.0F}};
};

// A region reads back as it was written across the chunks on both sides of the first cell, and a region that does not fit leaves every cell as it is.
TEST_F(TileMap3DTest, ReadsAndWritesTheCellsOfARegion) {
    const TileMap3D::Region region{.corner = {-18, -1, 15}, .width = 36, .height = 2, .depth = 2};
    std::vector<TileMap3D::Tile> cells(36U * 2U * 2U);
    for (std::size_t index = 0; index < cells.size(); index += 3) {
        cells[index] = {.tile = static_cast<std::int32_t>(index % 2), .orientation = TileOrientation3D::fromIndex(static_cast<int>(index % 24))};
    }

    map.setTile({17, 0, 16}, {.tile = 2});
    map.setTile({18, 0, 16}, {.tile = 2});
    map.writeCells(region, cells);
    EXPECT_EQ(map.readCells(region), cells);
    EXPECT_EQ(map.getTile({-15, -1, 15}), cells[3]);
    EXPECT_EQ(map.getTile({-18, 0, 15}), cells[36]);
    EXPECT_EQ(map.getTile({17, 0, 16}), TileMap3D::Tile{});
    EXPECT_EQ(map.getTile({18, 0, 16}).tile, 2);

    std::vector<TileMap3D::Tile> refused(cells.size());
    refused.back().tile = 3;
    EXPECT_THROW(map.writeCells(region, refused), std::out_of_range);
    EXPECT_THROW(map.writeCells(region, std::span(cells).first(5)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(map.readCells({.corner = {TileMap3D::kMaxCoordinate, 0, 0}, .width = 2, .height = 1, .depth = 1})), std::invalid_argument);
    EXPECT_EQ(map.readCells(region), cells);
}

// Each orientation is another rotation that points the top of the tile at its side, keeps the center of the cell in place and comes back from its rotation and from its number.
TEST_F(TileMap3DTest, TurnsATileIntoTwentyFourOrientationsAroundTheCenterOfItsCell) {
    static constexpr std::array<math::Vec3, 6> kSides{{{1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, {-1.0F, 0.0F, 0.0F}, {0.0F, -1.0F, 0.0F}, {0.0F, 0.0F, -1.0F}}};
    std::vector<math::Mat3> seen;
    for (int index = 0; index < TileOrientation3D::kCount; ++index) {
        SCOPED_TRACE(index);
        const TileOrientation3D orientation = TileOrientation3D::fromIndex(index);
        const math::Mat3 matrix = orientation.toMatrix();
        EXPECT_EQ(matrix.getDeterminant(), 1.0F);
        EXPECT_EQ(matrix * math::Vec3::up(), kSides[static_cast<std::size_t>(orientation.up)]);
        EXPECT_EQ(std::ranges::find(seen, matrix), seen.end());
        seen.push_back(matrix);

        EXPECT_EQ(orientation.getIndex(), index);
        EXPECT_EQ(TileOrientation3D::fromRotation(orientation.toRotation()), orientation);
        EXPECT_EQ(map.getPlacement({1, 2, -1}, orientation).apply({0.0F, 1.5F, 0.0F}), map.getCenter({1, 2, -1}));
    }

    const math::Quat nudged = TileOrientation3D{Direction::Left, 3}.toRotation() * math::Quat::fromAxisAngle(math::Vec3::up(), 0.4F);
    EXPECT_EQ(TileOrientation3D::fromRotation(nudged), (TileOrientation3D{Direction::Left, 3}));
}

// A building that `procedural3d::TileGrid3D` holds stands in the map exactly as the grid places its models, in each of the four quarter turns, and its empty cells empty those of the map.
TEST_F(TileMap3DTest, TakesAGridOfTilesWithItsQuarterTurns) {
    procedural3d::TileGrid3D grid(5, 2, 1);
    for (int turns = 0; turns < procedural3d::TileGrid3D::kTurns; ++turns) {
        grid.setTile({turns, 1, 0}, {.tile = 1, .turns = turns});
    }

    const spatial3d::Cell3D corner{-2, 3, 17};
    map.setTile({2, 4, 17}, {.tile = 0});
    map.setTiles(grid, corner);
    EXPECT_EQ(map.size(), 4U);

    std::vector<math::Mat4> placements;
    for (int x = 0; x < 4; ++x) {
        const spatial3d::Cell3D cell{corner.x + x, corner.y + 1, corner.z};
        ASSERT_EQ(map.getTile(cell).tile, 1);
        placements.push_back(map.getPlacement(cell, map.getTile(cell).orientation));
    }

    const math::Vec3 size = map.getCellSize();
    const math::Vec3 origin{static_cast<float>(corner.x) * size.x, static_cast<float>(corner.y) * size.y, static_cast<float>(corner.z) * size.z};
    EXPECT_EQ(placements, grid.getTransforms(1, {.cellSize = size, .origin = origin}));
}

// A box of cells crosses chunks and negative cells, an emptied chunk leaves the map, and a call that the map refuses changes nothing.
TEST_F(TileMap3DTest, FillsAndEmptiesCellsAcrossItsChunks) {
    map.fill({3, 0, 17}, {-2, 1, 15}, {.tile = 2, .orientation = {Direction::Back, 1}});
    EXPECT_EQ(map.size(), 6U * 2U * 3U);
    EXPECT_EQ(map.getChunks().size(), 4U);
    EXPECT_EQ(map.getTile({-2, 1, 16}), (TileMap3D::Tile{.tile = 2, .orientation = {Direction::Back, 1}}));
    EXPECT_EQ(map.getTile({-3, 1, 16}).tile, TileMap3D::Tile::kEmpty);
    EXPECT_EQ(map.getExtent(), std::pair(spatial3d::Cell3D{-2, 0, 15}, spatial3d::Cell3D{3, 1, 17}));

    map.fill({-1000, -1000, -1000}, {-1, 1000, 1000}, {});
    EXPECT_EQ(map.getChunks().size(), 2U);
    EXPECT_EQ(map.getExtent(), std::pair(spatial3d::Cell3D{0, 0, 15}, spatial3d::Cell3D{3, 1, 17}));

    const std::uint64_t revision = map.getRevision();
    EXPECT_THROW(map.setTile({0, 0, 0}, {.tile = 3}), std::out_of_range);
    EXPECT_THROW(map.setTile({TileMap3D::kMaxCoordinate + 1, 0, 0}, {.tile = 0}), std::invalid_argument);
    EXPECT_THROW(map.fill({-10000, 0, -10000}, {10000, 0, 10000}, {.tile = 0}), std::invalid_argument);
    EXPECT_EQ(map.getRevision(), revision);

    map.clear();
    EXPECT_EQ(map.getExtent(), std::nullopt);
}

// A ray names the cell that it enters, the side and the empty cell in front of it, where a person puts the next block, on a map that is moved and turned, past a hole and across chunks.
TEST_F(TileMap3DTest, FindsTheFirstFullCellAlongARay) {
    map.setTransform(math::Mat4::compose({100.0F, 0.0F, 0.0F}, math::Quat::fromAxisAngle(math::Vec3::up(), 1.57079633F), {1.0F, 1.0F, 1.0F}));
    map.setTile({40, 0, 0}, {.tile = 1});
    map.setTile({50, 0, 0}, {.tile = 1});

    // The `x` of the map points along negative `z` of the world, and its `z` along `x`.
    const math::Vec3 start{102.0F, 1.0F, 10.0F};
    const std::optional<TileMap3D::Hit> hit = map.raycast({start, {0.0F, 0.0F, -2.0F}, 180.0F});
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->cell, (spatial3d::Cell3D{40, 0, 0}));
    EXPECT_EQ(hit->neighbor, (spatial3d::Cell3D{39, 0, 0}));
    EXPECT_EQ(hit->side, Direction::Left);
    EXPECT_NEAR(hit->distance, 90.0F, 0.01F);
    EXPECT_NEAR(hit->fraction, 0.5F, 0.001F);
    EXPECT_NEAR(hit->point.z, -80.0F, 0.01F);
    EXPECT_NEAR(hit->normal.z, 1.0F, 0.001F);
    EXPECT_EQ(map.getCell(hit->point - hit->normal * 0.1F), hit->cell);

    EXPECT_FALSE(map.raycast({start, {0.0F, 0.0F, -1.0F}, 80.0F}).has_value());
    EXPECT_FALSE(map.raycast({start, {0.0F, 0.0F, 1.0F}}).has_value());

    const std::optional<TileMap3D::Hit> inside = map.raycast({map.getCenter({50, 0, 0}), {0.0F, -1.0F, 0.0F}});
    ASSERT_TRUE(inside.has_value());
    EXPECT_EQ(inside->distance, 0.0F);
    EXPECT_EQ(inside->side, Direction::Up);
    EXPECT_EQ(inside->neighbor, (spatial3d::Cell3D{50, 1, 0}));
}

// What bounces off a block starts on one of its sides and leaves it behind, on the borders of the chunks too, while a ray that heads into the block meets that side.
TEST_F(TileMap3DTest, LeavesTheBlockWhoseSideARayStartsOn) {
    TileMap3D blocks(tileset);
    blocks.fill({0, 0, 0}, {15, 0, 0}, {.tile = 1});
    EXPECT_FALSE(blocks.raycast({{0.0F, 0.5F, 0.5F}, {-1.0F, 0.0F, 0.0F}}).has_value());
    EXPECT_FALSE(blocks.raycast({{16.0F, 0.5F, 0.5F}, {1.0F, 0.0F, 0.0F}}).has_value());
    EXPECT_FALSE(blocks.raycast({{4.5F, 0.5F, 1.0F}, {0.0F, 0.0F, 1.0F}}).has_value());
    EXPECT_FALSE(blocks.raycast({{4.5F, 0.5F, 0.0F}, {0.5F, 0.0F, -1.0F}}).has_value());

    const std::optional<TileMap3D::Hit> hit = blocks.raycast({{16.0F, 0.5F, 0.5F}, {-0.1F, -1.0F, 0.0F}});
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->cell, (spatial3d::Cell3D{15, 0, 0}));
    EXPECT_EQ(hit->neighbor, (spatial3d::Cell3D{16, 0, 0}));
    EXPECT_EQ(hit->side, Direction::Right);
}

// A saved map names its tiles, so it comes back over a tileset that lists them in another order, and one that names a tile that is gone leaves the cells as they are.
TEST_F(TileMap3DTest, SavesItsCellsByTheNamesOfTheTiles) {
    map.fill({-3, 0, 0}, {20, 0, 0}, {.tile = 0});
    map.setTile({4, 0, 0}, {.tile = 2, .orientation = {Direction::Down, 3}});
    const core::Json saved = map.save();

    TileMap3D other(makeTileset({"stairs", "roof", "floor"}));
    other.restore(core::JsonReader(saved, "level.tilemap3d"));
    EXPECT_EQ(other.getCellSize(), map.getCellSize());
    EXPECT_EQ(other.size(), 24U);
    EXPECT_EQ(other.getTile({20, 0, 0}), (TileMap3D::Tile{.tile = 2}));
    EXPECT_EQ(other.getTile({4, 0, 0}), (TileMap3D::Tile{.tile = 0, .orientation = {Direction::Down, 3}}));

    TileMap3D without(makeTileset({"floor"}));
    without.setTile({9, 9, 9}, {.tile = 0});
    try {
        without.restore(core::JsonReader(saved, "level.tilemap3d"));
        FAIL() << "The map took a tile that its tileset lacks.";
    } catch (const std::exception& error) {
        EXPECT_NE(std::string(error.what()).find("stairs"), std::string::npos) << error.what();
    }

    // A damaged file that repeats a cell is refused, so what it asks for never outgrows a map.
    const core::Json repeated{{"tiles", {"floor"}}, {"runs", {0, 0, 0, 4, 0, 4, 3, 0, 0, 1, 0, 4}}};
    EXPECT_THROW(without.restore(core::JsonReader(repeated, "level.tilemap3d")), std::invalid_argument);

    EXPECT_EQ(without.size(), 1U);
    EXPECT_EQ(without.getTile({9, 9, 9}).tile, 0);
}

// Only the tiles that people walk on reach the mesh of paths, each as its area at its place in the world, and a tile without a surface gives it nothing.
TEST_F(TileMap3DTest, GivesANavigationMeshItsWalkableTiles) {
    static_cast<void>(tileset->addTile({.name = "road", .navigationMesh = makeFloor(), .area = "road"}));
    static_cast<void>(tileset->addTile({.name = "pit", .navigationMesh = makeFloor(), .area = "none"}));
    static_cast<void>(tileset->addTile({.name = "roof", .navigable = false, .navigationMesh = makeFloor()}));
    map.setTransform(math::Mat4::fromLinear(math::Mat3::identity(), {0.0F, 10.0F, 0.0F}));
    for (std::int32_t tile = 0; tile < 6; ++tile) {
        map.setTile({tile, 0, 0}, {.tile = tile});
    }

    navigation3d::SourceGeometry3D geometry;
    map.addTo(geometry);
    ASSERT_EQ(geometry.getTriangleCount(), 2U);
    EXPECT_EQ(geometry.getTriangleAreas()[0], geometry.requireArea("road"));
    EXPECT_EQ(geometry.getTriangleAreas()[1], navigation3d::SourceGeometry3D::kNoneArea);
    EXPECT_EQ(geometry.getVertices()[0], 6.5F);
    EXPECT_EQ(geometry.getVertices()[1], 10.0F);
}

} // namespace haylen::terrain3d
