#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Runs the surface shaders of the engine, the materials with shaders of their own, the batches and the time of render worlds of `haylen.graphics3d` from Lua on the headless engine.
class SurfaceShaders3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            collections = require('haylen.collections')
            graphics3d = require('haylen.graphics3d')
            mesh = graphics3d.newMesh({positions = {m.vec3(-1, -1, 0), m.vec3(1, -1, 0), m.vec3(0, 1, 0)}, indices = {1, 2, 3}})
            nodesWorld = require('haylen.nodes').newWorld()
            world = graphics3d.renderWorld(nodesWorld)
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(SurfaceShaders3DTest, GivesMaterialsTheSurfacesOfTheEngineAndTheirUniforms) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local water = graphics3d.newMaterial({shader = graphics3d.surfaceShader('water')})
        water:set('water_color', {0.1, 0.3, 0.4, 0.8})
        local color = water:get('water_color')
        return tostring(water.shader ~= nil) .. ' ' .. string.format('%.1f %.1f', color.b, color.a)
    )"), "true 0.4 0.8");
    // clang-format on
    EXPECT_EQ(lua("local ok, message = pcall(graphics3d.surfaceShader, 'lava') return message"), "The engine has no surface shader \"lava\". The surface shaders are \"bend\", \"effects\", \"energy\", \"foliage\", \"fur\", \"impostor\", \"particle\", \"retro\", \"terrain\", \"trail\", \"vertexAnimation\" and \"water\".");
}

TEST_F(SurfaceShaders3DTest, WritesTheWindOfFoliage) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local foliage = graphics3d.newMaterial({shader = graphics3d.surfaceShader('foliage')})
        graphics3d.setWind(foliage, {direction = m.vec3(0, 0, 2), strength = 0.3, benders = {{center = m.vec3(1, 0, 1), radius = 2}}})
        local direction = foliage:get('wind_direction')
        return string.format('%g %g', direction.b, direction.a)
    )"), "1 0.3");
    // clang-format on
    EXPECT_NE(lua("local foliage = graphics3d.newMaterial({shader = graphics3d.surfaceShader('foliage')}) local ok, message = pcall(graphics3d.setWind, foliage, {gusts = 1}) return message").find("Unknown option \"gusts\"."), std::string::npos);
}

// As the origin of a world moves, `shiftWind` moves the benders and the phase that the table of a wind keeps.
TEST_F(SurfaceShaders3DTest, KeepsTheWindInPlaceAsTheOriginMoves) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local wind = {direction = m.vec3(1, 0, 0), gustLength = 8, benders = {{center = m.vec3(70, 0, 1), radius = 2}}}
        graphics3d.shiftWind(wind, m.dvec3(66, 0, 0))
        return string.format('%.3f %g', wind.phase.x, wind.benders[1].center.x)
    )"), "0.250 4");
    // clang-format on
}

// The bend writes the place of its material along the curve and returns the box that holds the bent mesh.
TEST_F(SurfaceShaders3DTest, BendsAMaterialAlongACurve) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local pipe = graphics3d.newMaterial({shader = graphics3d.surfaceShader('bend')})
        local curve = m.spline3d({{0, 0, 0}, {4, 0, 0}})
        local box = graphics3d.setBend(pipe, m.box3d({-0.5, -0.5, -1}, {0.5, 0.5, 1}), curve, {offset = 1})
        return string.format('%g %s', pipe:get('bend_place').b, tostring(box.max.x >= 2 and box.max.y >= 0.5 and box.max.z >= 0.5))
    )"), "1 true");
    // clang-format on
    EXPECT_NE(lua("graphics3d.setBend(graphics3d.newMaterial({shader = graphics3d.surfaceShader('foliage')}), m.box3d({0, 0, 0}, {1, 1, 1}), m.spline3d({{0, 0, 0}, {4, 0, 0}}))").find("Only a material whose surface shader bends along a curve takes a bend"), std::string::npos);
}

TEST_F(SurfaceShaders3DTest, WritesACoatOfFurAndTheWindOfTheScene) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local coat = graphics3d.newMaterial({shader = graphics3d.surfaceShader('fur'), alphaMode = 'mask', shells = 24})
        graphics3d.setFur(coat, {length = 0.06, density = m.vec2(90, 60), droop = 0.5, thickness = 0.5, lengthVariation = 0.25})
        graphics3d.setSceneWind({direction = m.vec3(0, 0, 2), strength = 0.5})
        local shape, strands = coat:get('fur_shape'), coat:get('fur_strands')
        local wind = graphics3d.parameters('haylen_wind').wind_direction
        return string.format('%d %.2f %g %g %g %g %g', coat.shells, shape.r, shape.g, strands.r, strands.g, wind[3], wind[4])
    )"), "24 0.06 0.5 90 60 1 0.5");
    // clang-format on
    EXPECT_NE(lua("graphics3d.newMaterial({shells = 4})").find("Only a material whose surface shader draws in shells"), std::string::npos);
    EXPECT_NE(lua("graphics3d.setFur(graphics3d.newMaterial(), {})").find("Only a material with the fur surface shader"), std::string::npos);
    EXPECT_NE(lua("local coat = graphics3d.newMaterial({shader = graphics3d.surfaceShader('fur'), alphaMode = 'mask'}) graphics3d.setFur(coat, {strands = 4})").find("Unknown option \"strands\"."), std::string::npos);
}

// The options change those of the preset, the values change what its shader starts with, and the hits reach the material whose shader reads them.
TEST_F(SurfaceShaders3DTest, MakesTheMaterialOfAPresetWithTheOptionsAndValuesOfTheTable) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local rust = graphics3d.newMaterial({preset = 'dissolve', doubleSided = false, values = {dissolve_amount = 0.25}})
        local shield = graphics3d.newMaterial({preset = 'shield'})
        graphics3d.addShieldHit(shield, m.vec3(1, 2, 3), 4)
        local hits = shield:get('hit_points')
        return string.format('%s %s %g %g %g', rust.alphaMode, rust.doubleSided, rust:get('dissolve_amount'), hits[3], hits[4])
    )"), "mask false 0.25 3 4");
    // clang-format on
    EXPECT_NE(lua("local ok, message = pcall(graphics3d.newMaterial, {preset = 'ice', shader = graphics3d.surfaceShader('water')}) return message").find("A material takes a \"preset\" or a \"shader\", not both"), std::string::npos);
    EXPECT_NE(lua("local ok, message = pcall(graphics3d.newMaterial, {preset = 'dissolve', values = {melt = 1}}) return message").find("has no uniform named \"melt\"."), std::string::npos);
    EXPECT_NE(lua("local ok, message = pcall(graphics3d.newMaterial, {preset = 'brick', baseColor = 'red'}) return message").find("The preset \"brick\" takes its color from \"surface_color\" in \"values\", not from \"baseColor\"."), std::string::npos);
    EXPECT_NE(lua("local ok, message = pcall(graphics3d.newMaterial, {preset = 'water', metallic = 1}) return message").find("The preset \"water\" never reads \"metallic\", so leave it out."), std::string::npos);
    EXPECT_EQ(lua("return string.format('%g', graphics3d.newMaterial({preset = 'ice', roughness = 0.5}).roughness)"), "0.5");
}

TEST_F(SurfaceShaders3DTest, DrawsBatchesAndMovesTheTimeOfTheWorld) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local instance = world:add({mesh = mesh, materials = {graphics3d.newMaterial()}})
        local copies = collections.newFloatBuffer(32)
        for copy = 0, 1 do
            for axis = 0, 3 do copies[copy * 16 + axis * 5 + 1] = 1 end
            copies[copy * 16 + 13] = copy * 3
        end
        world:setBatch(instance, copies)
        local batched = tostring(instance.batched) .. ' ' .. instance.batchSize
        world:clearBatch(instance)
        world.time = 5
        world.timeScale = 0.5
        return batched .. ' ' .. tostring(instance.batched) .. ' ' .. world.time .. ' ' .. world.timeScale
    )"), "true 2 false 5.0 0.5");
    // clang-format on
}

TEST_F(SurfaceShaders3DTest, FadesOnlySurfacesWithAShaderSoftly) {
    EXPECT_EQ(lua("local particle = graphics3d.newMaterial({shader = graphics3d.surfaceShader('particle'), alphaMode = 'blend', softDistance = 0.5}) return particle.softDistance"), "0.5");
    EXPECT_NE(lua("local ok, message = pcall(graphics3d.newMaterial, {softDistance = 0.5}) return message").find("Only a material with a surface shader and without transmission fades softly"), std::string::npos);
    EXPECT_EQ(lua("local quad = graphics3d.newImpostorMesh() return quad.box.min.y .. ' ' .. quad.box.max.y"), "0.0 1.0");
}

} // namespace haylen::lua::graphics3d
