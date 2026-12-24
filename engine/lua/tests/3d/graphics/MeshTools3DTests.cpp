#include <gtest/gtest.h>

#include <string>

#include "support/GiveUpCheck.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Changes mesh data with `graphics3d.meshTools` on the headless engine, with the tools that return at once and those that answer a promise from the workers.
class MeshTools3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("m = require('haylen.math') async = require('async') graphics3d = require('haylen.graphics3d') tools = graphics3d.meshTools");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    bool waitFor(const std::string& expression) {
        return fixture.frameUntil([&] { return lua("return " + expression) == "true"; });
    }

    test::LuaFixture fixture;
};

TEST_F(MeshTools3DTest, WeldsSimplifiesAndSubdividesMeshData) {
    fixture.runLua("box = graphics3d.primitives.box({tangents = false}) welded = tools.weld(box, {attributeTolerance = 10})");

    EXPECT_EQ(lua("return welded.vertexCount"), "8");
    EXPECT_EQ(lua("return tools.subdivide(welded, {scheme = 'catmullClark'}).indexCount"), "216");
    EXPECT_EQ(lua("local sphere = graphics3d.primitives.sphere({tangents = false}) local simple, error = tools.simplify(sphere, {ratio = 0.25, maxError = 0.1}) return tostring(simple.indexCount < sphere.indexCount) .. ' ' .. tostring(error >= 0)"), "true true");
    EXPECT_EQ(lua("return #tools.generateLods(graphics3d.primitives.sphere(), {levels = 2, maxError = 1}).lods"), "2");
}

TEST_F(MeshTools3DTest, ReturnsListsAndUndoesStrokes) {
    EXPECT_EQ(lua("return table.concat(tools.stripToList({1, 2, 3, 4}), ' ')"), "1 2 3 3 2 4");
    EXPECT_EQ(lua("local hull = tools.convexHull({m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0), m.vec3(0, 0, 1), m.vec3(0.1, 0.1, 0.1)}) return hull.indexCount"), "12");
    EXPECT_EQ(lua("return #tools.samplePoints(graphics3d.primitives.sphere(), {count = 5, seed = 3})"), "5");

    fixture.runLua("function top(data) local most = -math.huge for _, position in ipairs(data:attribute('position')) do most = math.max(most, position.y) end return most end");
    fixture.runLua("sphere = graphics3d.primitives.sphere() before = top(sphere) undo = tools.sculpt(sphere, {center = m.vec3(0, 0.5, 0), radius = 0.3, strength = 0.2})");
    EXPECT_EQ(lua("return tostring(undo.vertexCount > 0) .. ' ' .. tostring(top(sphere) > before)"), "true true");
    fixture.runLua("tools.undo(sphere, undo)");
    EXPECT_EQ(lua("return tostring(top(sphere) == before)"), "true");
}

// Vertices that a script quantizes make a mesh with the same attributes, and an attribute refuses a format that it does not take.
TEST_F(MeshTools3DTest, InterleavesQuantizedVerticesThatAMeshTakes) {
    fixture.runLua("box = graphics3d.primitives.box({tangents = false}) vertices = tools.interleave(box, {'position', {attribute = 'normal', format = 'octahedral'}, {attribute = 'uv0', format = 'short'}})");

    EXPECT_EQ(lua("return vertices.stride .. ' ' .. vertices.attributes.position .. ' ' .. vertices.attributes.normal.offset .. ' ' .. vertices.attributes.normal.format .. ' ' .. #vertices.data"), "20 0 12 octahedral 480");
    EXPECT_EQ(lua("local mesh = graphics3d.newMesh({vertices = vertices, indices = box:indices()}) return table.concat(mesh.attributes, ' ')"), "position normal uv0");
    EXPECT_NE(lua("tools.interleave(box, {{attribute = 'uv0', format = 'byte'}})").find("The attribute \"uv0\" of a mesh takes the formats \"full\", \"half\" and \"short\", not \"byte\"."), std::string::npos);
    EXPECT_NE(lua("tools.interleave(box, {{format = 'half'}})").find("A table of the attributes to interleave needs the name of its attribute in \"attribute\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMesh({vertices = {data = vertices.data, stride = 20, attributes = {position = 0, bitangent = 12}}})").find("Unknown option \"bitangent\"."), std::string::npos);
}

// The light of a target goes through the dilation and the stitch in its own buffer and becomes the image of a light map.
TEST_F(MeshTools3DTest, FinishesALightmapForAMaterial) {
    // clang-format off
    fixture.runLua(R"(
        local collections = require('haylen.collections')
        local unwrapped = tools.unwrap(graphics3d.primitives.plane({tangents = false}), {resolution = 64})
        plane = unwrapped.mesh
        light = {width = unwrapped.width, height = unwrapped.height, light = collections.newFloatBuffer(64 * 64 * 4, 1)}
        tools.dilateLightmap(plane, light, 2)
        tools.stitchLightmap(plane, light, {iterations = 4})
        material = graphics3d.newMaterial({mapTexture = graphics3d.newMapTexture({tools.encodeLightmap(light)}), lightMap = {layer = 1, texCoord = 1}, lightMapRange = 8})
    )");
    // clang-format on

    EXPECT_EQ(lua("return light.light[1]"), "1.0");
    EXPECT_NE(lua("tools.stitchLightmap(plane, light, {passes = 4})").find("Unknown option \"passes\"."), std::string::npos);
    EXPECT_NE(lua("light.width = 16 tools.dilateLightmap(plane, light)").find("A lightmap of 16 by 64 texels holds 4096 numbers, four for each texel, not 16384."), std::string::npos);
}

TEST_F(MeshTools3DTest, RunsTheSlowToolsOnTheWorkers) {
    // clang-format off
    fixture.runLua(R"(
        done = false
        async.spawn(function()
            local welded = tools.weldAsync(graphics3d.primitives.box({tangents = false}), {attributeTolerance = 10}):await()
            local unwrapped = tools.unwrapAsync(graphics3d.primitives.box({tangents = false}), {resolution = 128}):await()
            local pair = tools.merge({{mesh = graphics3d.primitives.box(), transform = m.compose({-2, 0, 0}), slots = {2}}, {mesh = graphics3d.primitives.sphere(), transform = m.compose({2, 0, 0}), slots = {2}}})
            local parts = tools.separateAsync(pair):await()
            result = welded.vertexCount .. ' ' .. tostring(unwrapped.mesh:has('uv1')) .. ' ' .. unwrapped.width .. ' ' .. #parts .. ' ' .. parts[1].vertexCount .. ' ' .. #pair.submeshes .. ' ' .. pair.submeshes[1].material
            done = true
        end)
    )");
    // clang-format on

    ASSERT_TRUE(waitFor("done"));
    EXPECT_EQ(lua("return result"), "8 true 128 2 24 1 2");
}

// Every slow tool gives its call up when the owner ends or the cancellation is cancelled first, and the app goes on.
TEST_F(MeshTools3DTest, GivesUpTheSlowToolsWhenTheOwnerOrTheCancellationEndsFirst) {
    test::GiveUpCheck check(fixture);
    // clang-format off
    fixture.runLua(R"(
        box = graphics3d.primitives.box({tangents = false})
        rail = m.spline3d({{0, 0, 0}, {1, 1, 0}, {2, 0, 0}})
        local calls = {
            mergeAsync = function(options) return tools.mergeAsync({box, box}, options) end,
            weldAsync = function(options) return tools.weldAsync(box, options) end,
            separateAsync = function(options) return tools.separateAsync(box, options) end,
            simplifyAsync = function(options) return tools.simplifyAsync(box, options) end,
            generateLodsAsync = function(options) return tools.generateLodsAsync(box, options) end,
            optimizeAsync = function(options) return tools.optimizeAsync(box, options) end,
            subdivideAsync = function(options) return tools.subdivideAsync(box, options) end,
            tessellateAsync = function(options) return tools.tessellateAsync(box, 0.25, options) end,
            addBarycentricsAsync = function(options) return tools.addBarycentricsAsync(box, options) end,
            convexHullAsync = function(options) return tools.convexHullAsync({m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0), m.vec3(0, 0, 1)}, options) end,
            bendAsync = function(options) return tools.bendAsync(box, rail, options) end,
            unwrapAsync = function(options) return tools.unwrapAsync(box, options) end,
        }
        for name, call in pairs(calls) do
            giveUp('meshTools.' .. name, 'owner', call({owner = owner}))
            giveUp('meshTools.' .. name, 'cancel', call({cancel = cancellation}))
        end
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on

    EXPECT_EQ(check.settle(), "");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(lua("local lined, sources = tools.addBarycentrics(box, {edgeAngle = 0.1}) return #sources == lined.vertexCount * 4 and #lined:attribute('barycentric') == lined.vertexCount"), "true");
    EXPECT_NE(lua("tools.weldAsync(box, {owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
    EXPECT_NE(lua("tools.optimizeAsync(box, {owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
}

} // namespace haylen::lua::graphics3d
