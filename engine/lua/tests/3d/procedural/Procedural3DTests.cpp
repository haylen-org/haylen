#include <gtest/gtest.h>

#include <chrono>
#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::procedural3d {

// Runs the generators of `haylen.procedural3d` from Lua on the headless engine.
class Procedural3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("procedural3d = require('haylen.procedural3d') m = require('haylen.math')");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // Runs an asynchronous call in a task and waits until it stores its result in the global `done`.
    void await(const std::string& call) {
        fixture.runLua("done = nil require('async').spawn(function() done = {(" + call + "):await()} end)");
        ASSERT_TRUE(fixture.frameUntil([this] { return lua("return done ~= nil") == "true"; }, std::chrono::seconds(10)));
    }

    test::LuaFixture fixture;
};

TEST_F(Procedural3DTest, DigsASolidAndBuildsItsSurface) {
    // clang-format off
    fixture.runLua(R"(
        field = procedural3d.newDistanceField({width = 17, height = 17, depth = 17, spacing = 0.5, origin = {-4, -4, -4}, edits = {
            {shape = 'sphere', radius = 3, relief = {seed = 3, frequency = 0.2, amplitude = 0.3, octaves = 2}},
            {operation = 'paint', shape = 'box', center = {0, 3, 0}, size = {8, 2, 8}, color = '#FF00FF00'},
        }})
        whole = procedural3d.surface(field, {method = 'marchingCubes'})
    )");
    // clang-format on
    EXPECT_EQ(lua("return field.width .. ' ' .. field.spacing .. ' ' .. field.band .. ' ' .. field.bounds.max.x .. ' ' .. #field:values()"), "17 0.5 2.0 4.0 4913");
    EXPECT_EQ(lua("return tostring(whole.vertexCount > 100 and whole:has('color') and whole:has('normal'))"), "true");

    // The job works on the solid as it was at the call, while the field goes on changing.
    fixture.runLua("later = procedural3d.surfaceAsync(field, {method = 'marchingCubes'}) hit = field:raycast(m.ray3d({0, 4, 0}, {0, -1, 0})) changed = field:apply({operation = 'subtract', shape = 'sphere', center = hit.point, radius = 1, blend = 0.5})");
    await("later");
    EXPECT_EQ(lua("return tostring(done[1].vertexCount == whole.vertexCount)"), "true");
    EXPECT_EQ(lua("return tostring(changed:contains(hit.point)) .. ' ' .. tostring(field:distanceAt(hit.point) > 0.5) .. ' ' .. tostring(field:distanceAt({9, 0, 0}))"), "true true nil");
    EXPECT_EQ(lua("return tostring(field:apply({shape = 'sphere', center = {90, 0, 0}, radius = 1})) .. ' ' .. tostring(procedural3d.surface(field, {region = m.box3d({3.5, 3.5, 3.5}, {4, 4, 4})}))"), "nil nil");
    EXPECT_NE(lua("procedural3d.surface(field, {region = m.box3d({0 / 0, -4, -4}, {4, 4, 4})})").find("The region of a distance field needs corners that are numbers."), std::string::npos);
}

TEST_F(Procedural3DTest, TakesTheDistancesOfTheApp) {
    fixture.runLua("field = procedural3d.newDistanceField({width = 9, height = 9, depth = 9, spacing = 1}) field:fill(function(x, y, z) return y - 4.5 end) other = field:copy() other:setValues(field:values())");
    EXPECT_EQ(lua("return field:distanceAt({4, 6, 4}) .. ' ' .. other:distanceAt({4, 4, 4}) .. ' ' .. procedural3d.surface(other).box.max.y"), "1.5 -0.5 4.5");
    EXPECT_NE(lua("field:setValues({1, 2})").find("The distance field has 729 samples, but the list holds 2 distances."), std::string::npos);
    EXPECT_NE(lua("field:apply({shape = 'noise'})").find("needs a relief"), std::string::npos);
    EXPECT_NE(lua("field:apply({operation = 'paint'})").find("needs a color"), std::string::npos);
    EXPECT_NE(lua("field:apply({shape = 'sphere', relief = {speed = 1}})").find("Unknown option \"speed\"."), std::string::npos);
}

// A game saves what the player dug and painted, and a surface built from what it loads looks the same.
TEST_F(Procedural3DTest, KeepsThePaintOfASolidThatItSaves) {
    fixture.runLua("local options = {width = 9, height = 9, depth = 9, spacing = 1} field = procedural3d.newDistanceField(options) field:apply({center = {4, 4, 4}, radius = 2, color = {0.25, 0.5, 0.75, 1}}) loaded = procedural3d.newDistanceField(options) loaded:setValues(field:values())");
    EXPECT_EQ(lua("return tostring(loaded:colors())"), "nil");
    fixture.runLua("before = loaded.revision loaded:setColors(field:colors()) first = procedural3d.surface(field):values('color') second = procedural3d.surface(loaded):values('color')");
    EXPECT_EQ(lua("for place = 1, #first do if first[place] ~= second[place] then return 'another color' end end return #first > 0 and #first == #second and loaded.revision > before"), "true");
    EXPECT_NE(lua("loaded:setColors({1, 1, 1, 1})").find("The distance field has 729 samples, but the list holds 1 colors."), std::string::npos);
    EXPECT_NE(lua("loaded:setColors({1, 1})").find("take 4 numbers for each sample, but the list holds 2."), std::string::npos);
    fixture.runLua("loaded:setColors(nil)");
    EXPECT_EQ(lua("return tostring(loaded:colors())"), "nil");
}

TEST_F(Procedural3DTest, TakesTheSolidOfAMesh) {
    // clang-format off
    fixture.runLua(R"(
        local pyramid = require('haylen.spatial3d').newMeshBvh({m.vec3(1, 1, 1), m.vec3(3, 1, 1), m.vec3(1, 3, 1), m.vec3(1, 1, 3)}, {1, 3, 2, 1, 2, 4, 1, 4, 3, 2, 3, 4})
        field = procedural3d.newDistanceField({width = 9, height = 9, depth = 9, spacing = 0.5, mesh = pyramid})
        later = procedural3d.newDistanceFieldAsync({width = 9, height = 9, depth = 9, spacing = 0.5, mesh = pyramid})
        revision = field.revision
        kept = tostring(field:addMesh(pyramid)) .. ' ' .. field.revision - revision
    )");
    // clang-format on
    await("later");
    EXPECT_EQ(lua("return kept .. ' ' .. field:distanceAt({1, 1.5, 0.5}) .. ' ' .. tostring(field:distanceAt({1.5, 1.5, 1.5}) < 0) .. ' ' .. tostring(field:normalAt({1.5, 1.5, 0.5}).z < -0.99) .. ' ' .. tostring(done[1]:distanceAt({1.5, 1.5, 1.5}) < 0)"), "nil 0 0.5 true true true");
}

// A game fills the ground, digs the block under the pointer, puts one in front of it and builds the chunks that changed.
TEST_F(Procedural3DTest, DigsAWorldOfBlocks) {
    // clang-format off
    fixture.runLua(R"(
        world = procedural3d.newVoxelVolume({chunkSize = 8})
        world:fillGround({width = 2, depth = 2, bottom = -2, heights = {3, 3, 3, 5}, layers = {{block = 2}, {block = 1}}})
        looks = {kinds = {{material = 1}, {material = 1, top = 2, color = '#FF00FF00'}}}
        hit = world:raycast(m.ray3d({0.5, 20, 0.5}, {0, -1, 0}))
        meshes = #world:takeChanges()
        whole = procedural3d.voxelMesh(world, {0, 0, 0}, looks)
        later = procedural3d.voxelMeshAsync(world, {0, 0, 0}, looks)
        world:setBlock(hit.cell, 0)
        world:setBlock(hit.cell + hit.normal * 9, 7)
    )");
    // clang-format on
    await("later");
    EXPECT_EQ(lua("return meshes .. ' ' .. tostring(hit.cell == m.vec3(0, 2, 0)) .. ' ' .. hit.block .. ' ' .. hit.distance .. ' ' .. world:blockAt({0, 2, 0}) .. ' ' .. world:blockAt({1, 4, 1})"), "2 true 2 17.0 0 2");
    EXPECT_EQ(lua("return #whole.submeshes .. ' ' .. tostring(done[1].vertexCount == whole.vertexCount) .. ' ' .. tostring(procedural3d.voxelMesh(world, {5, 5, 5}, looks))"), "2 true nil");

    // A chunk travels as bytes to a save or to another player.
    fixture.runLua("other = procedural3d.newVoxelVolume({chunkSize = 8}) for _, chunk in ipairs(world:chunks()) do other:setChunkBlocks(chunk, world:chunkBlocks(chunk)) end");
    EXPECT_EQ(lua("return #world:chunks() .. ' ' .. other:blockAt({0, 11, 0}) .. ' ' .. tostring(other:chunkBlocks({0, 0, 0}) == world:chunkBlocks({0, 0, 0}))"), "3 7 true");
    EXPECT_NE(lua("world:setBlock({0.5, 0, 0}, 1)").find("are vectors of whole numbers"), std::string::npos);
    EXPECT_NE(lua("procedural3d.voxelMesh(world, {0, 1, 0}, looks)").find("The chunk holds the block 7, but the list of kinds describes only 2."), std::string::npos);
}

// A world grows while the player digs, and a call that is given up or that raises changes nothing.
TEST_F(Procedural3DTest, GrowsAWorldInAJobAroundThePlayer) {
    // clang-format off
    fixture.runLua(R"(
        world = procedural3d.newVoxelVolume()
        ground = {width = 20, depth = 20, heights = {}, layers = {{block = 1}}}
        for place = 1, 400 do ground.heights[place] = 4 end
        given = require('haylen').newCancellation()
        ground.cancel = given
        world:fillGroundAsync(ground)
        given:cancel()
        ground.cancel = nil
        later = world:fillGroundAsync(ground)
        world:setBlock({2, 3, 2}, 9)
    )");
    // clang-format on
    await("later");
    EXPECT_EQ(lua("return world:blockAt({2, 3, 2}) .. ' ' .. world:blockAt({3, 3, 2}) .. ' ' .. world:blockAt({19, 0, 19}) .. ' ' .. #world:takeChanges()"), "9 1 1 4");
    await("world:fillVeinsAsync({low = {0, 0, 0}, high = {19, 3, 19}, level = -2, replaces = 1})");
    EXPECT_EQ(lua("return world:blockAt({2, 3, 2}) .. ' ' .. world:blockAt({3, 3, 2}) .. ' ' .. #world:chunks()"), "9 0 1");
    EXPECT_NE(lua("world:fillVeinsAsync({frequency = 0})").find("The frequency of the veins"), std::string::npos);

    EXPECT_NE(lua("ground.cancel = 1 world:fillGroundAsync(ground)").find("The option \"cancel\" takes a"), std::string::npos);
    await("world:fillVeinsAsync({low = {0, 0, 0}, high = {1, 1, 1}, level = 2, replaces = 1})");
    EXPECT_EQ(lua("return world:blockAt({3, 3, 2})"), "0");
}

TEST_F(Procedural3DTest, WearsTheHeightsOfATerrain) {
    // clang-format off
    fixture.runLua(R"(
        heights = {}
        for z = 0, 32 do for x = 0, 32 do heights[#heights + 1] = 10 + 8 * math.sin(x * 0.4) * math.cos(z * 0.3) end end
        ground = {heights = heights, width = 33, depth = 33, spacing = 1, rain = {seed = 2, drops = 2000, radius = 2}, slides = {passes = 5, restAngle = 0.7}}
        eroded = procedural3d.erode(ground)
        later = procedural3d.erodeAsync(ground)
        terrain = require('haylen.terrain3d').newTerrain({resolution = 33, size = 32, height = 40})
        terrain:setHeights(eroded.heights)
    )");
    // clang-format on
    await("later");
    EXPECT_EQ(lua("local same = true for i = 1, #heights do same = same and done[1].heights[i] == eroded.heights[i] and math.abs(heights[i] - eroded.worn[i] + eroded.settled[i] - eroded.heights[i]) < 0.001 end return tostring(same) .. ' ' .. #eroded.worn"), "true 1089");
    EXPECT_NE(lua("procedural3d.erode({heights = heights, width = 9, depth = 9})").find("The grid of the erosion has 9 by 9 heights, but the list holds 1089."), std::string::npos);
}

// A game fills a street from names on the sides of its pieces, keeps the cells it chose and draws each piece as one batch.
TEST_F(Procedural3DTest, FitsTilesTogetherAndPlacesTheirModels) {
    // clang-format off
    fixture.runLua(R"(
        fixed = procedural3d.newTileGrid({width = 5, height = 1, depth = 3})
        fixed:setTile({2, 0, 1}, 1, 1)
        tiles = {
            {sides = {right = 'grass', left = 'grass', back = 'grass', forward = 'grass', up = 'sky', down = 'ground'}},
            {turns = 2, sides = {right = 'road', left = 'road', back = 'grass', forward = 'grass', up = 'sky', down = 'ground'}},
        }
        street = {tiles = tiles, width = 5, height = 1, depth = 3, fixed = fixed, border = {right = 'grass', left = 'grass'}, seed = 3}
        town = procedural3d.waveFunctionCollapse(street)
        later = procedural3d.waveFunctionCollapseAsync(street)
        rules = procedural3d.waveFunctionCollapseRules({tiles = tiles})
        copies = town:matrices(1, {cellSize = {4, 1, 4}, origin = {-10, 0, 0}})
    )");
    // clang-format on
    await("later");
    EXPECT_EQ(lua("local tile, turns = town:tileAt({2, 0, 0}) local other = done[1]:tileAt({2, 0, 2}) return tile .. ' ' .. turns .. ' ' .. other .. ' ' .. tostring(rules:valid(town)) .. ' ' .. tostring(#copies > 0) .. ' ' .. #copies % 48"), "1 1 1 true true 0");
    EXPECT_EQ(lua("return tostring(rules:allowed(0, 1, 'right')) .. ' ' .. tostring(rules:allowed(0, 1, 'right', 0, 1)) .. ' ' .. rules:turns(1) .. ' ' .. rules:weight(1) .. ' ' .. rules.tileCount"), "false true 2 1.0 2");
    EXPECT_EQ(lua("local learned = procedural3d.waveFunctionCollapseRules({sample = town, periodicSample = {z = true}, turned = true, turns = {1, 2}}) return tostring(learned:allowed(1, 1, 'right')) .. ' ' .. tostring(learned:allowed(1, 1, 'up'))"), "true false");
    EXPECT_EQ(lua("street.border.back = 'wall' return tostring(procedural3d.waveFunctionCollapse(street))"), "nil");
    EXPECT_NE(lua("procedural3d.newTileGrid({}):setTile({1, 0, 0}, 0)").find("The cell (1, 0, 0) is outside the grid of tiles."), std::string::npos);
}

// A game plants trees and stones over its ground, keeps them off the house and draws each region of each kind as one batch.
TEST_F(Procedural3DTest, ScattersOverAGroundAndOverAMesh) {
    // clang-format off
    fixture.runLua(R"(
        heights = {}
        for z = 0, 20 do for x = 0, 20 do heights[#heights + 1] = x * 0.25 end end
        house = m.box3d({6, -10, 6}, {10, 10, 10})
        wood = {ground = {heights = heights, width = 21, depth = 21, origin = {0, 1, 0}}, method = 'poisson', spacing = 0.8, layers = {{maximum = 3, weights = {1}}, {minimum = 3, weights = {0, 1}}}, exclude = {house, m.sphere3d({0, 1, 0}, 2)}, regionSize = 10, seed = 4}
        batches = procedural3d.scatter(wood)
        later = procedural3d.scatterAsync(wood)
        inside, wrong, total = 0, 0, 0
        for _, batch in ipairs(batches) do
            for copy = 0, #batch.copies / 16 - 1 do
                local place = m.vec3(batch.copies[copy * 16 + 13], batch.copies[copy * 16 + 14], batch.copies[copy * 16 + 15])
                total = total + 1
                inside = inside + (house:contains(place) and 1 or 0)
                wrong = wrong + ((batch.type == 1) == (place.y <= 3) and 0 or 1)
            end
        end
    )");
    // clang-format on
    await("later");
    EXPECT_EQ(lua("return inside .. ' ' .. wrong .. ' ' .. tostring(total > 200) .. ' ' .. tostring(#batches >= 4)"), "0 0 true true");
    EXPECT_EQ(lua("local same = #done[1] == #batches for index, batch in ipairs(batches) do local other = done[1][index] same = same and other.type == batch.type and #other.copies == #batch.copies and other.copies[13] == batch.copies[13] end return tostring(same)"), "true");

    // A mesh takes a function of the point, which a job cannot call.
    fixture.runLua("sphere = require('haylen.graphics3d').primitives.sphere({radius = 5}) half = {mesh = sphere, density = 4, maxSlope = math.pi, alignToNormal = true, densityMap = function(point) return point.x > 0 and 1 or 0 end}");
    EXPECT_EQ(lua("local least, count = 1, 0 for _, batch in ipairs(procedural3d.scatter(half)) do for copy = 0, #batch.copies / 16 - 1 do least = math.min(least, batch.copies[copy * 16 + 13]) count = count + 1 end end return tostring(count > 100) .. ' ' .. tostring(least > 0)"), "true true");
    EXPECT_NE(lua("procedural3d.scatterAsync(half)").find("Asynchronous scattering takes a noise table for \"densityMap\" instead of a function."), std::string::npos);
    EXPECT_NE(lua("procedural3d.scatter({})").find("A scatter stands on a \"mesh\" or on a \"ground\", one of the two."), std::string::npos);
}

// Drops move in every frame on a mesh that a compute program or the task pool fills, and a statue of balls builds once.
TEST_F(Procedural3DTest, MeltsBallsThatMove) {
    // clang-format off
    fixture.runLua(R"(
        balls = {{position = {-0.4, 0, 0}, color = '#FFFF0000'}, {position = {0.4, 0, 0}, radius = 0.6}}
        numbers = require('haylen.collections').newFloatBuffer(16)
        numbers:set(1, {-0.4, 0, 0, 0.5, 1, 1, 0, 0, 0.4, 0, 0, 0.6, 1, 1, 1, 1})
        melted, same = procedural3d.metaballs(balls), procedural3d.metaballs(numbers, {reach = 2})
        later = procedural3d.metaballsAsync(balls)
        drops, still = procedural3d.newMetaballMesh({spacing = 0.2}), procedural3d.newMetaballMesh({box = m.box3d({-1, -1, -1}, {1, 1, 1}), maxTriangles = 5000, compute = false})
        drops:update(balls) still:update(numbers)
    )");
    // clang-format on
    await("later");

    // The workers build the drops, whose range names the triangles that they made, until the programs compiled in the background.
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("drops:update(balls) return tostring(drops.mesh.drawRange == nil)") == "true"; }));
    EXPECT_EQ(lua("return tostring(melted.vertexCount > 500) .. ' ' .. tostring(same.vertexCount == melted.vertexCount) .. ' ' .. tostring(done[1].vertexCount == melted.vertexCount) .. ' ' .. tostring(melted:has('color')) .. ' ' .. tostring(procedural3d.metaballs({}))"), "true true true true nil");
    EXPECT_EQ(lua("return tostring(drops.computed and drops.mesh.written) .. ' ' .. tostring(still.computed) .. ' ' .. still.maxTriangles .. ' ' .. still.mesh.vertexCount .. ' ' .. tostring(still.mesh.drawRange.indexCount > 500)"), "true false 5000 15000 true");

    fixture.runLua("still:update({})");
    EXPECT_EQ(lua("return still.mesh.drawRange.indexCount"), "0");
    EXPECT_NE(lua("still:update({{radius = 0}})").find("The ball 1 of the metaballs needs a finite position and strength and a radius above 0."), std::string::npos);
    EXPECT_NE(lua("still:update({{size = 1}})").find("Unknown option \"size\"."), std::string::npos);
    EXPECT_NE(lua("procedural3d.newMetaballMesh({maxTriangles = 0})").find("The mesh of the metaballs holds from 1 to 1048576 triangles."), std::string::npos);
}

// A program grows an oak in a job and a bush from rules, gives them bark and leaves, and takes the thick wood for a body.
TEST_F(Procedural3DTest, GrowsTrees) {
    // clang-format off
    fixture.runLua(R"(
        crown = {crown = m.box3d({-1, 1, -1}, {1, 3, 1}), shape = 'cone', pointCount = 200, thickness = {tipRadius = 0.02}, seed = 5}
        oak = procedural3d.spaceColonization(crown)
        bush = procedural3d.lSystem({axiom = 'X', rounds = 2, rules = {X = {{text = 'F[+X]F[-XL]', weight = 2}, {text = 'F[&XL]'}}, F = 'FF'}, seed = 5})
        fork = procedural3d.newTreeSkeleton({
            nodes = {{}, {position = {0, 1, 0}, parent = 1}, {position = {1, 2, 0}, parent = 2}, {position = {-1, 2, 0}, parent = 2}},
            leaves = {{node = 3, direction = {1, 0, 0}}},
            thickness = {tipRadius = 0.1, exponent = 2, taper = 0},
        })
        leafy = oak:mesh({leaves = {size = {0.2, 0.2}, cards = 2}, seed = 1})
        bare = oak:mesh({minRadius = 0.03, sides = 4})
        bush_mesh = bush:mesh()
        later = procedural3d.spaceColonizationAsync(crown)
    )");
    // clang-format on
    await("later");
    EXPECT_EQ(lua("return tostring(done[1].nodeCount == oak.nodeCount and oak.nodeCount > 50) .. ' ' .. tostring(oak.box.max.y > 2.5) .. ' ' .. tostring(bush.leafCount > 0)"), "true true true");
    EXPECT_EQ(lua("return #leafy.submeshes .. ' ' .. leafy.submeshes[2].material .. ' ' .. tostring(bare.vertexCount < leafy.vertexCount) .. ' ' .. tostring(bush_mesh.vertexCount > 0)"), "2 2 true true");
    await("oak:meshAsync({leaves = {size = {0.2, 0.2}, cards = 2}, seed = 1})");
    EXPECT_EQ(lua("return tostring(done[1].vertexCount == leafy.vertexCount)"), "true");

    EXPECT_EQ(lua("local wood = fork:segments({minRadius = 0.12}) return #fork:segments() .. ' ' .. #wood .. ' ' .. wood[1].to.y .. ' ' .. string.format('%.3f', wood[1].toRadius)"), "3 1 1.0 0.141");
    EXPECT_NE(lua("procedural3d.newTreeSkeleton({nodes = {{parent = 2}, {}}})").find("Node 1 of the tree must stand after the node it grows from."), std::string::npos);
    EXPECT_NE(lua("procedural3d.newTreeSkeleton({nodes = {{}}, leaves = {{}}})").find("The option \"node\" is the number of a node, from 1 for the first one, not 0."), std::string::npos);
    EXPECT_NE(lua("procedural3d.lSystem({rules = {FF = 'F'}})").find("The keys of \"rules\" are symbols of one character, such as \"F\"."), std::string::npos);
}

// An app plans a district, shows its ground and raises a house on a lot, whose picture faces the street.
TEST_F(Procedural3DTest, PlansACityAndRaisesItsBuildings) {
    // clang-format off
    fixture.runLua(R"(
        district = {outline = {{0, 0}, {300, 0}, {300, 200}, {0, 200}}, irregularity = 0, seed = 4}
        city = procedural3d.cityLayout(district)
        lots = city:lots()
        house = {floors = 2, groundFloorHeight = 4, windows = {size = {1, 1.4}}, roof = {shape = 'gable', pitch = 0.7}}
        home = procedural3d.buildingMesh(lots[1].outline, house)
        court = procedural3d.buildingMesh({{{0, 0}, {30, 0}, {30, 30}, {0, 30}}, {{10, 10}, {20, 10}, {20, 20}, {10, 20}}}, {roof = {parapetHeight = 0}})
        later = procedural3d.cityLayoutAsync(district)
    )");
    // clang-format on
    await("later");
    EXPECT_EQ(lua("return tostring(#done[1]:lots() == #lots and #lots > #city:blocks()) .. ' ' .. tostring(#city:blocks() == #city:streets() + 1) .. ' ' .. city:streets()[1].width"), "true true 18.0");
    EXPECT_EQ(lua("local fronts = 0 for _, lot in ipairs(lots) do if lot.outline[lot.front] and city:blocks()[lot.block] then fronts = fronts + 1 end end return tostring(fronts == #lots)"), "true");
    EXPECT_EQ(lua("local ground = city:groundMesh({curb = 0.2}) return #ground.submeshes .. ' ' .. string.format('%.1f', ground.box.max.y) .. ' ' .. #home.submeshes .. ' ' .. tostring(home.box.max.y > 7.2) .. ' ' .. court.box.max.y"), "3 0.2 3 true 9.0");
    await("procedural3d.buildingMeshAsync(lots[1].outline, house)");
    EXPECT_EQ(lua("return tostring(done[1].vertexCount == home.vertexCount)"), "true");
    EXPECT_NE(lua("procedural3d.cityLayout({})").find("The outline of a city takes from 3 to 256 corners, not 0."), std::string::npos);
}

// A game paints the colors and the normals of a rock from one pattern, whose sides meet, and a volume of clouds.
TEST_F(Procedural3DTest, PaintsTexturesOfNoise) {
    // clang-format off
    fixture.runLua(R"(
        stone = {width = 32, height = 16, seed = 3, layers = {{kind = 'edges', frequency = {4, 2}, warp = 0.3}, {frequency = 4, amount = 0.5, blend = 'multiply'}}}
        rock = procedural3d.texturePattern(stone)
        clouds = procedural3d.texturePattern({width = 8, height = 8, depth = 4, seed = 3})
        steps = procedural3d.newTexturePattern({width = 3, height = 1, values = {0, 0.5, 1}})
        picture = steps:image({stops = {{0, '#FF000000'}, {1, '#FFFF0000'}}})
        later = procedural3d.texturePatternAsync(stone)
    )");
    // clang-format on
    await("later");
    EXPECT_EQ(lua("local one, two = rock:values(), done[1]:values() for place = 1, #one do if one[place] ~= two[place] then return 'apart' end end return #one .. ' ' .. tostring(rock.repeating)"), "512 true");
    EXPECT_EQ(lua("return picture:pixel(0, 0):toHex() .. ' ' .. picture:pixel(2, 0):toHex() .. ' ' .. steps:normalMap({relief = 0}):pixel(1, 0):toHex()"), "#FF000000 #FFFF0000 #FF8080FF");
    EXPECT_EQ(lua("return #clouds:pixels() .. ' ' .. clouds:image(nil, {slice = 3}).width .. ' ' .. clouds.depth"), "1024 8 4");
    await("rock:normalMapAsync({relief = 0.1})");
    EXPECT_EQ(lua("return done[1].width .. ' ' .. done[1].height"), "32 16");

    EXPECT_NE(lua("clouds:image(nil, {slice = 4})").find("The pattern of the texture has 4 slices, which count from 0, so it has no slice 4."), std::string::npos);
    EXPECT_NE(lua("procedural3d.texturePattern({layers = {{frequency = 2.5}}})").find("Layer 1 of the texture needs a frequency of whole numbers from 1 to 4096."), std::string::npos);
    EXPECT_NE(lua("procedural3d.texturePattern({layers = {}})").find("The pattern of a texture takes from 1 to 32 layers, not 0."), std::string::npos);
}

// An app without the plugin reads which key of its `haylen.json` brings it.
TEST_F(Procedural3DTest, NamesThePluginThatCombinesMeshes) {
    fixture.runLua("box = require('haylen.graphics3d').primitives.box()");
    EXPECT_NE(lua("procedural3d.combine(box, box)").find("Combining meshes needs the plugin \"haylen.procedural3d.manifold\", which is off by default. Add it to \"engine.add\" in \"haylen.json\" to use it."), std::string::npos);
    EXPECT_NE(lua("procedural3d.combineAsync(box, box)").find("\"haylen.procedural3d.manifold\""), std::string::npos);
}

// A game cuts a door into a wall with a material of its own, at once and in a job.
TEST(Procedural3DBooleansTest, CutsADoorIntoAWall) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Booleans", "identifier": "com.haylen.app.booleans", "engine": {"add": ["haylen.procedural3d.manifold"]}})"}});
    // clang-format off
    fixture.runLua(R"(
        procedural3d, primitives, m = require('haylen.procedural3d'), require('haylen.graphics3d').primitives, require('haylen.math')
        wall, door = primitives.box({size = {4, 3, 0.5}}), primitives.box({size = {1, 2, 1}})
        cut = {operation = 'subtract', transform = m.compose({0, -0.5, 0}), material = 2}
        open = procedural3d.combine(wall, door, cut)
        gone = procedural3d.combine(door, primitives.box({size = {9, 9, 9}}), {operation = 'subtract'})
        require('async').spawn(function() done = procedural3d.combineAsync(wall, door, cut):await() end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return done ~= nil") == "true"; }, std::chrono::seconds(10)));
    EXPECT_EQ(fixture.lua("return tostring(open.vertexCount > wall.vertexCount) .. ' ' .. tostring(done.vertexCount == open.vertexCount) .. ' ' .. tostring(gone)"), "true true nil");
    EXPECT_NE(fixture.lua("procedural3d.combine(wall, door, {material = 0})").find("counts the material slots of the mesh from 1"), std::string::npos);
    EXPECT_NE(fixture.lua("procedural3d.combine(primitives.plane(), door)").find("first mesh"), std::string::npos);
}

} // namespace haylen::lua::procedural3d
