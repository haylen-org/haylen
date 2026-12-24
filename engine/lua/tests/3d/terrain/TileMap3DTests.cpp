#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::terrain3d {

// Lays out maps of tiles of `haylen.terrain3d` from Lua on the headless engine.
class TileMap3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            graphics3d = require('haylen.graphics3d')
            terrain3d = require('haylen.terrain3d')
            stone = graphics3d.newMaterial()
            block = graphics3d.newMesh(graphics3d.primitives.box(), {keepData = true})
            tileset = terrain3d.newTileset({
                {name = 'block', mesh = block, materials = {stone}, transform = m.compose({0, 0.5, 0}), collider = 'box', friction = 0.7},
                {name = 'water', navigationMesh = graphics3d.primitives.box(), area = 'water'},
            })
            map = terrain3d.newTileMap({tileset = tileset})
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // The message of the error that a call raises.
    std::string failure(const std::string& call) {
        return lua("local ok, message = pcall(function() " + call + " end) return message");
    }

    test::LuaFixture fixture;
};

// A script keeps a region of cells before it changes and puts it back, and lays a region out of the names of tiles.
TEST_F(TileMap3DTest, ReadsAndWritesARegionOfCells) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        map:setTile({-1, 0, 0}, 'block', 3, 'left')
        local before = map:readCells({corner = {-1, 0, 0}, width = 2, height = 1, depth = 2})
        map:writeCells({corner = {-1, 0, 0}, width = 2, height = 1, depth = 2, tiles = {'water', -1, -1, 'block'}})
        local tile, turns, up = map:tileAt({0, 0, 1})
        local laid = map:tileAt({-1, 0, 0}) .. ' ' .. tile .. ' ' .. turns .. ' ' .. up
        map:writeCells(before)
        tile, turns, up = map:tileAt({-1, 0, 0})
        return laid .. ', ' .. tile .. ' ' .. turns .. ' ' .. up .. ' ' .. map.tileCount .. ' ' .. table.concat(before.tiles, ' ')
    )"), "1 0 0 up, 0 3 left 1 0 -1 -1 -1");
    // clang-format on
    EXPECT_EQ(failure("map:writeCells({corner = {0, 0, 0}, width = 2, height = 1, depth = 1, tiles = {0}})"), "test:1: A region of 2 cells of a tile map takes as many tiles, but it was given 1.");
}

// Tiles go by their number or their name, and a cell answers its tile with the turns and the side that its top points at.
TEST_F(TileMap3DTest, EditsAndReadsCells) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        map:setTile({1, 2, 3}, 'block', 5, 'left')
        map:fill({0, 0, 0}, {3, 0, 3}, 1)
        map:setTile({0, 0, 0})
        local tile, turns, up = map:tileAt({1, 2, 3})
        local empty = map:tileAt({0, 0, 0})
        local extent = map.extent
        return tile .. ' ' .. turns .. ' ' .. up .. ' ' .. empty .. ' ' .. map.tileCount .. ' ' .. tostring(extent.min == m.vec3(0, 0, 0)) .. ' ' .. tostring(extent.max == m.vec3(3, 2, 3))
    )"), "0 1 left -1 16 true true");
    EXPECT_EQ(lua(R"(
        local turns, up = terrain3d.tileOrientation(terrain3d.tileRotation(3, 'forward'))
        return turns .. ' ' .. up .. ' ' .. tostring(map:placement({1, 2, 3}) == m.compose({1.5, 2, 3.5}))
    )"), "3 forward true");
    // clang-format on
    EXPECT_EQ(failure("map:setTile({0, 0, 0}, 'lava')"), "test:1: The tileset has no tile named \"lava\".");
    EXPECT_NE(failure("map:setTile({0.5, 0, 0}, 0)").find("whole numbers"), std::string::npos);
    EXPECT_EQ(failure("terrain3d.newTileMap({tileset = tileset, size = 2})"), "test:1: Unknown option \"size\".");
}

// A click of a person puts the next block where the ray says, in the space of the world.
TEST_F(TileMap3DTest, PicksTheCellUnderARay) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        map.transform = m.compose({10, 0, 0})
        map:setTile({0, 0, 0}, 'block')
        local hit = map:raycast(m.ray3d({10.5, 5, 0.5}, {0, -1, 0}))
        map:setTile(hit.neighbor, 'block')
        return tostring(hit.cell == m.vec3(0, 0, 0)) .. ' ' .. hit.side .. ' ' .. hit.distance .. ' ' .. hit.normal.y .. ' ' .. map:tileAt({0, 1, 0}) .. ' ' .. tostring(map:cellAt(hit.point + m.vec3(0, 0.1, 0)) == hit.neighbor) .. ' ' .. tostring(map:raycast(m.ray3d({0, 5, 0}, {0, 1, 0})))
    )"), "true up 4.0 1.0 0 true nil");
    // clang-format on
}

// The cells of a building that `haylen.procedural3d` made land in the map, a saved map comes back, also an empty one, and only the walkable tiles reach the paths.
TEST_F(TileMap3DTest, TakesGridsSavesItsCellsAndFeedsThePaths) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local grid = require('haylen.procedural3d').newTileGrid({width = 2, height = 1, depth = 1})
        grid:setTile({0, 0, 0}, 1, 3)
        map:setTiles(grid, {5, 0, 0})
        local tile, turns = map:tileAt({5, 0, 0})
        local twin = terrain3d.newTileMap({tileset = tileset})
        twin:restore(map:save())
        local geometry = require('haylen.navigation3d').newSourceGeometry()
        twin:addTo(geometry)
        local copied = twin.tileCount
        map:clear()
        twin:restore(map:save())
        return tile .. ' ' .. turns .. ' ' .. copied .. ' ' .. geometry.triangleCount .. ' ' .. twin.tileCount
    )"), "1 3 1 12 0");
    // clang-format on
}

// A tile changes through the table that `tile` returned, and every map of the tileset takes it.
TEST_F(TileMap3DTest, ChangesATileInPlace) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local tile = tileset:tile('block')
        tile.friction = 0.25
        tile.collider = 'mesh'
        tileset:setTile('block', tile)
        local changed = tileset:tile(0)
        return changed.friction .. ' ' .. changed.collider .. ' ' .. tostring(changed.mesh.vertexCount == block.vertexCount) .. ' ' .. tostring(changed.materials[1] == stone) .. ' ' .. tileset:addTile({name = 'gap'}) .. ' ' .. tostring(tileset:findTile('door')) .. ' ' .. map.tileset.tileCount .. ' ' .. tostring(map.tileset == tileset)
    )"), "0.25 mesh true true 2 nil 3 true");
    // clang-format on
    EXPECT_EQ(failure("tileset:addTile({name = 'door', node = 'door'})"), "test:1: The options \"node\", \"colliderNode\" and \"navigationNode\" name nodes of the option \"model\", which the tile lacks.");
}

// A map joins into meshes at once or on a worker, whose promise answers the same pieces.
TEST_F(TileMap3DTest, BakesTheMapIntoMeshes) {
    // clang-format off
    fixture.runLua(R"(
        map:fill({0, 0, 0}, {7, 0, 0}, 'block')
        pieces = map:bake({pieceCells = 4, lightmap = {resolution = 128}})
        require('async').spawn(function() baked = map:bakeAsync({pieceCells = 4}):await() end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return tostring(baked ~= nil)") == "true"; }));
    EXPECT_EQ(lua("return #pieces .. ' ' .. #pieces[1].materials .. ' ' .. tostring(pieces[1].materials[1] == stone) .. ' ' .. #baked .. ' ' .. baked[2].mesh.indexCount"), "2 1 true 2 144");
}

// The component of a node draws and collides with the map, and answers its bodies.
TEST_F(TileMap3DTest, DrawsAndCollidesThroughTheComponentOfANode) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        world = require('haylen.nodes').newWorld()
        physics = require('haylen.physics3d').world(world)
        node = require('haylen.nodes3d').tree(world):add({position = {100, 2, 0}})
        level = node:addComponent('tileMap3d')
        local empty = tostring(terrain3d.tileMap(level))
        map:setTile({0, 0, 0}, 'block')
        terrain3d.setTileMap(level, map)
        return empty .. ' ' .. tostring(terrain3d.tileMap(level) == map) .. ' ' .. tostring(map:centerOf({0, 0, 0}))
    )"), "nil true Vec3(100.5, 2.5, 0.5)");
    fixture.frames(1);
    EXPECT_EQ(lua(R"(
        local hit = physics:raycast(m.ray3d({100.5, 30, 0.5}, {0, -1, 0}))
        local bodies = terrain3d.bodies(level)
        terrain3d.setTileMap(level, nil)
        return tostring(math.abs(hit.point.y - 3) < 0.01) .. ' ' .. #bodies .. ' ' .. tostring(bodies[1] == hit.body) .. ' ' .. tostring(terrain3d.tileMap(level))
    )"), "true 1 true nil");
    // clang-format on
}

} // namespace haylen::lua::terrain3d
