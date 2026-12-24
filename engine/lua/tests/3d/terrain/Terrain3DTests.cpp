#include <gtest/gtest.h>

#include <string>

#include "HillsPlugin.h"
#include "support/LuaFixture.hpp"

namespace haylen::lua::terrain3d {

// Runs terrains and their tiles of `haylen.terrain3d` from Lua on the headless engine.
class Terrain3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            terrain3d = require('haylen.terrain3d')
            terrain = terrain3d.newTerrain({resolution = 33, size = 32, height = 20, chunkCells = 8, layers = 2, densityMaps = 1})
            local heights = {}
            for row = 0, 32 do
                for column = 0, 32 do heights[#heights + 1] = column * 0.25 end
            end
            terrain:setHeights(heights)
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture{{}, nullptr, {.appPlugins = {{.id = "c-hills", .entry = &haylen_plugin_c_hills}}}};
};

TEST_F(Terrain3DTest, AnswersHeightsNormalsAndRays) {
    EXPECT_EQ(lua("return terrain:heightAt(4, 10) .. ' ' .. tostring(terrain:heightAt(40, 10))"), "1.0 nil");
    EXPECT_EQ(lua("local n = terrain:normalAt(4, 10) return tostring(math.abs(n.x + 0.2425) < 0.001)"), "true");
    EXPECT_EQ(lua("local hit = terrain:raycast(m.ray3d({8, 30, 8}, {0, -1, 0})) return hit.point.y .. ' ' .. hit.distance"), "2.0 28.0");
    EXPECT_EQ(lua("return terrain.resolution .. ' ' .. terrain.size .. ' ' .. terrain.spacing .. ' ' .. terrain.levelCount .. ' ' .. terrain.bounds.max.y"), "33 32.0 1.0 3 8.0");
    EXPECT_EQ(lua("local heights = terrain:heights() return #heights .. ' ' .. heights[5] .. ' ' .. heights[33 + 5]"), "1089 1.0 1.0");
    EXPECT_EQ(lua("terrain.position = m.vec3(100, 2, 0) return terrain:heightAt(104, 10) .. ' ' .. tostring(terrain:heightAt(4, 10))"), "3.0 nil");
}

TEST_F(Terrain3DTest, TakesSixteenBitHeightsFromBytes) {
    EXPECT_EQ(lua("local t = terrain3d.newTerrain({resolution = 3, size = 2, height = 10, chunkCells = 2}) t:setHeights(string.pack('<' .. string.rep('I2', 9), 0, 0, 0, 0, 65535, 0, 0, 0, 0)) return t:sample(1, 1)"), "10.0");
    EXPECT_EQ(lua("local t = terrain3d.newTerrain({resolution = 3, size = 2, chunkCells = 2}) t:setHeights(string.pack('<' .. string.rep('f', 9), 0, 0, 0, 0, 2.5, 0, 0, 0, 0), {format = 'float32'}) return t:sample(1, 1)"), "2.5");
    EXPECT_NE(lua("local ok, message = pcall(terrain.setHeights, terrain, 'ab', {format = 'half'}) return message").find("unknown value 'half'"), std::string::npos);
    EXPECT_EQ(lua("local ok, message = pcall(terrain3d.newTerrain, {resolution = 3, roughness = 1}) return message:match('Unknown option.*')"), "Unknown option \"roughness\".");
}

TEST_F(Terrain3DTest, EditsWithBrushesAndUndoes) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local before = terrain:sample(16, 16)
        local edit = terrain:applyBrush({kind = 'raise', center = {16, 0, 16}, radius = 3, strength = 1, falloff = 0, undo = true})
        local raised = terrain:sample(16, 16)
        local redo = terrain:undo(edit)
        return raised - before .. ' ' .. terrain:sample(16, 16) - before .. ' ' .. edit.columns .. ' ' .. redo.rows
    )"), "1.0 0.0 7 7");
    EXPECT_EQ(lua(R"(
        terrain:applyBrush({kind = 'paint', center = {4, 0, 4}, radius = 2, strength = 1, falloff = 0, layer = 2})
        terrain:applyBrush({kind = 'density', center = {4, 0, 4}, radius = 2, strength = 1, falloff = 0, layer = 1})
        terrain:applyBrush({kind = 'hole', center = {20, 0, 20}, radius = 0.5})
        return terrain:weight(2, 4, 4) .. ' ' .. terrain:weight(1, 4, 4) .. ' ' .. terrain:density(1, 4, 4) .. ' ' .. tostring(terrain:isHole(20, 20)) .. ' ' .. terrain.holeCount
    )"), "255 0 255 true 1");
    EXPECT_EQ(lua(R"(
        terrain:setHole(3, 3)
        local cut = terrain:isHole(3, 3)
        terrain:setHole(3, 3, false)
        return tostring(cut) .. ' ' .. tostring(terrain:isHole(3, 3)) .. ' ' .. terrain:sampleDensity(1, 4, 4) .. ' ' .. tostring(terrain:sampleDensity(1, 40, 4) == 0)
    )"), "true false 1.0 true");
    // clang-format on
    EXPECT_EQ(lua("local ok, message = pcall(terrain.applyBrush, terrain, {kind = 'paint', layer = 3}) return message"), "A brush paints one of the paint layers of the terrain, and this terrain has 2.");
    EXPECT_EQ(lua("local ok, message = pcall(terrain.applyBrush, terrain, {kind = 'dig'}) return tostring(message:find('dig') ~= nil)"), "true");
}

TEST_F(Terrain3DTest, WritesARegionAndPutsItBack) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local field = terrain3d.newTerrain({resolution = 33, size = 32, chunkCells = 8, layers = 2})
        local nothing = field:writeRegion({column = 4, row = 4, columns = 2, rows = 1, holes = string.char(0, 1)})
        local edit = field:writeRegion({column = 4, row = 4, columns = 2, rows = 1, heights = {1.5, 2}, weights = string.char(1, 0, 0, 1), undo = true})
        local written = field:readRegion({column = 5, row = 4, columns = 1, rows = 1})
        local painted = field:weight(2, 5, 4)
        field:undo(edit)
        return ('%s %g %d %s %g %d'):format(tostring(nothing), written:heights()[1], painted, tostring(field:isHole(5, 4)), field:sample(5, 4), field:weight(2, 5, 4))
    )"), "nil 2 255 true 0 0");
    // clang-format on
    EXPECT_NE(lua("terrain:writeRegion({columns = 2, rows = 2, heights = {1}})").find("The heights of this region of the terrain take 4 values, but it was given 1."), std::string::npos);
}

TEST_F(Terrain3DTest, PicksChunksAndBuildsTheirMeshes) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local chunks = terrain:selectChunks({1, 5, 1}, {lodDistance = 2})
        local nearest = chunks[1]
        for _, chunk in ipairs(chunks) do
            if chunk.bounds.min.x == 0 and chunk.bounds.min.z == 0 then nearest = chunk end
        end
        local mesh = terrain:newChunkMesh(nearest)
        return #chunks > 1 and nearest.level .. ' ' .. nearest.tile.column .. ' ' .. tostring(nearest.origin) .. ' ' .. mesh.vertexCount
    )"), "0 0 Vec3(0.0, 0.0, 0.0) 81");
    // clang-format on
    EXPECT_EQ(lua("local ok, message = pcall(terrain.newChunkMesh, terrain, {level = 9, column = 0, row = 0}) return message"), "The terrain has no chunk of level 9 at column 0 and row 0. Pass a chunk that \"selectChunks\" returned.");
}

TEST_F(Terrain3DTest, BecomesAPhysicsShapeANavigationSourceAndScatteredInstances) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local physics3d = require('haylen.physics3d')
        local navigation3d = require('haylen.navigation3d')
        local shape = terrain:newCollisionShape()
        local nodesWorld = require('haylen.nodes').newWorld()
        local world = physics3d.world(nodesWorld)
        world:addBody({type = 'static', shape = shape})
        local hit = world:raycast(m.ray3d({8, 30, 8}, {0, -1, 0}))
        local geometry = navigation3d.newSourceGeometry()
        terrain:addTo(geometry, {area = 'grass'})
        terrain:applyBrush({kind = 'density', center = {16, 0, 16}, radius = 40, strength = 1, falloff = 0, layer = 1})
        local instances = terrain:scatter({map = 1, spacing = 4, seed = 3})
        return shape.kind .. ' ' .. tostring(math.abs(hit.point.y - 2) < 0.01) .. ' ' .. geometry.triangleCount .. ' ' .. tostring(#instances > 0 and #instances % 8 == 0)
    )"), "heightField true 2048 true");
    // clang-format on
}

// An editor saves the whole ground as byte strings and gives them to another terrain of the same options.
TEST_F(Terrain3DTest, HandsOutItsWeightsDensityAndHolesAsBytes) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        terrain:applyBrush({kind = 'paint', center = {4, 0, 4}, radius = 2, strength = 1, falloff = 0, layer = 2})
        terrain:applyBrush({kind = 'density', center = {4, 0, 4}, radius = 2, strength = 1, falloff = 0, layer = 1})
        terrain:setHole(20, 20)
        local twin = terrain3d.newTerrain({resolution = 33, size = 32, height = 20, chunkCells = 8, layers = 2, densityMaps = 1})
        twin:setWeights(terrain:weights())
        twin:setDensityValues(terrain:densityValues())
        twin:setHoles(terrain:holes())
        return twin:weight(2, 4, 4) .. ' ' .. twin:weight(1, 4, 4) .. ' ' .. twin:weight(1, 9, 9) .. ' ' .. twin:density(1, 4, 4) .. ' ' .. tostring(twin:isHole(20, 20)) .. ' ' .. twin.holeCount
    )"), "255 0 255 255 true 1");
    // clang-format on
    EXPECT_EQ(lua("local ok, message = pcall(terrain.setWeights, terrain, 'ab') return tostring(message:find('but it was given 2.', 1, true) ~= nil)"), "true");
}

// A component of a node takes a terrain or tiles, answers what it holds and gives the bodies of its collider.
TEST_F(Terrain3DTest, DrawsAndCollidesThroughTheComponentOfANode) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        world = require('haylen.nodes').newWorld()
        physicsWorld = require('haylen.physics3d').world(world)
        node = require('haylen.nodes3d').tree(world):add({position = {100, 2, 0}})
        ground = node:addComponent('terrain3d', {collider = true, lodDistance = 3, layerTiles = {2, 6}})
        local empty = tostring(terrain3d.terrain(ground))
        terrain3d.setTerrain(ground, terrain)
        return empty .. ' ' .. tostring(terrain3d.terrain(ground).position) .. ' ' .. tostring(terrain3d.tiles(ground)) .. ' ' .. ground:get('lodDistance')
    )"), "nil Vec3(100.0, 2.0, 0.0) nil 3.0");
    fixture.frames(1);
    EXPECT_EQ(lua(R"(
        local hit = physicsWorld:raycast(m.ray3d({108, 30, 8}, {0, -1, 0}))
        local bodies = terrain3d.bodies(ground)
        return tostring(math.abs(hit.point.y - 4) < 0.01) .. ' ' .. #bodies .. ' ' .. tostring(bodies[1] == hit.body)
    )"), "true 1 true");
    EXPECT_EQ(lua(R"(
        local tiles = terrain3d.newTiles({tile = {resolution = 17, size = 16, chunkCells = 4}, loadRadius = 10, unloadRadius = 20})
        terrain3d.setTiles(ground, tiles)
        return tostring(terrain3d.terrain(ground)) .. ' ' .. tostring(terrain3d.tiles(ground).position)
    )"), "nil Vec3(100.0, 2.0, 0.0)");
    // clang-format on
}

TEST_F(Terrain3DTest, StreamsTilesAroundAViewer) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local tiles = terrain3d.newTiles({tile = {resolution = 17, size = 16, chunkCells = 4}, loadRadius = 10, unloadRadius = 20})
        local ones = {}
        for sample = 1, 17 * 17 do ones[sample] = 1 end
        local changes = tiles:update({8, 0, 8})
        for _, key in ipairs(changes.wanted) do
            local tile = tiles:newTile(key.column, key.row)
            tile:setHeights(ones)
            tiles:place(key.column, key.row, tile)
        end
        local chunks = tiles:selectChunks({8, 4, 8})
        local mesh = tiles:newChunkMesh(chunks[1])
        local height = tiles:heightAt(20, 4)
        tiles.position = m.vec3(0, 3, 0)
        local moved = tiles:heightAt(20, 4)
        local far = tiles:update({100, 0, 8})
        return #changes.wanted .. ' ' .. changes.wanted[1].column .. ' ' .. height .. ' ' .. tostring(mesh ~= nil) .. ' ' .. moved .. ' ' .. #far.released .. ' ' .. tiles.tileCount
    )"), "5 0 1.0 true 4.0 5 0");
    // clang-format on
    EXPECT_EQ(lua("local tiles = terrain3d.newTiles({tile = {resolution = 17, size = 16, chunkCells = 4}, loadRadius = 10, unloadRadius = 20}) local ok, message = pcall(tiles.place, tiles, 3, 3, tiles:newTile(3, 3)) return message"), "The terrain tiles do not wait for the tile at column 3 and row 3, which is placed or was let go while it loaded.");
}

// A script streams the ground of a plugin by the name of its source and hears of each tile, until it ends the stream.
TEST_F(Terrain3DTest, StreamsTheTilesOfASourceOfAPlugin) {
    // clang-format off
    fixture.runLua(R"(
        land = terrain3d.newTiles({tile = {resolution = 17, size = 16, chunkCells = 4}, loadRadius = 10, unloadRadius = 20})
        stream = terrain3d.newStream(land, {source = 'c-hills.hills', maxJobs = 2})
        placed, failed, released = 0, {}, 0
        stream:on('placed', function(tile) placed = placed + 1 end)
        stream:on('failed', function(tile) failed[#failed + 1] = tile.column .. ' ' .. tile.row .. ' ' .. tile.error end)
        stream:on('released', function(tile) released = released + 1 end)
        stream:update({56, 0, 24})
    )");
    ASSERT_TRUE(fixture.frameUntil([&] { return lua("return stream.pendingCount == 0") == "true"; }));
    EXPECT_EQ(lua("return placed .. ' ' .. land:heightAt(56, 24) .. ' ' .. table.concat(failed, ', ')"), "4 31.0 4 1 The hills end after column 3.");
    EXPECT_EQ(lua("stream:update({1000, 0, 24}) stream:destroy() return released .. ' ' .. tostring(stream.destroyed) .. ' ' .. stream.tiles.tileCount"), "5 true 0");
    // clang-format on
    EXPECT_EQ(lua("local ok, message = pcall(terrain3d.newStream, land, {source = 'ocean-kit.sea-floor'}) return message"), "No source of terrain tiles is named \"ocean-kit.sea-floor\". Add the plugin that brings it to \"plugins\" in \"haylen.json\".");
}

// A surface paints the terrain with the terrain surface shader: it makes the array of the weights on its first update and gives the material its layers.
TEST_F(Terrain3DTest, PaintsTheTerrainThroughItsSurface) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local graphics3d = require('haylen.graphics3d')
        local material = graphics3d.newMaterial({shader = graphics3d.surfaceShader('terrain')})
        local surface = terrain3d.newSurface({layers = {{tile = 2}, {tile = 6, roughness = 0.4}}, stochasticCell = 4})
        local before = tostring(surface.weights == nil)
        surface:update(terrain, material)
        local layers = material:get('terrain_layers')
        surface:setOptions({stochasticCell = 8})
        surface:update(terrain, material)
        local kept = material:get('terrain_layers')[5]
        return before .. ' ' .. tostring(surface.weights ~= nil) .. ' ' .. layers[1] .. ' ' .. layers[5] .. ' ' .. kept
    )"), "true true 2.0 6.0 6.0");
    // clang-format on
    EXPECT_NE(lua("local ok, message = pcall(terrain3d.newSurface, {layers = {{size = 2}}}) return message").find("size"), std::string::npos);
}

} // namespace haylen::lua::terrain3d
