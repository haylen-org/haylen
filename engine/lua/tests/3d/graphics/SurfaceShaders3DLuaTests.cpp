#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Runs the surface shaders of the engine, the materials with shaders of their own, the batches and the time of render worlds of `haylen.graphics3d` from Lua on the headless engine.
class SurfaceShaders3DLuaTest : public ::testing::Test {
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

TEST_F(SurfaceShaders3DLuaTest, GivesMaterialsTheSurfacesOfTheEngineAndTheirUniforms) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local water = graphics3d.newMaterial({shader = graphics3d.surfaceShader('water')})
        water:set('water_color', {0.1, 0.3, 0.4, 0.8})
        local color = water:get('water_color')
        return tostring(water.shader ~= nil) .. ' ' .. string.format('%.1f %.1f', color.b, color.a)
    )"), "true 0.4 0.8");
    // clang-format on
    EXPECT_EQ(lua("local ok, message = pcall(graphics3d.surfaceShader, 'lava') return message"), "The engine has no surface shader \"lava\". The surface shaders are \"foliage\", \"impostor\", \"particle\", \"terrain\", \"trail\" and \"water\".");
}

TEST_F(SurfaceShaders3DLuaTest, WritesWavesOfWaterAndTheWindOfFoliage) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local water = graphics3d.newMaterial({shader = graphics3d.surfaceShader('water')})
        graphics3d.setWaves(water, m.gerstnerWaves3d({{direction = {1, 0}, wavelength = 10, amplitude = 0.5}}), 3)
        graphics3d.setWaves(water, {{direction = {0, 1}, wavelength = 5, amplitude = 0.2}}, 4)
        local header = water:get('water_count')
        local foliage = graphics3d.newMaterial({shader = graphics3d.surfaceShader('foliage')})
        graphics3d.setWind(foliage, {direction = m.vec3(0, 0, 2), strength = 0.3, benders = {{center = m.vec3(1, 0, 1), radius = 2}}})
        local direction = foliage:get('wind_direction')
        return string.format('%g %g %g %g %g', header.r, header.g, header.b, direction.b, direction.a)
    )"), "1 4 3 1 0.3");
    // clang-format on
    EXPECT_NE(lua("local foliage = graphics3d.newMaterial({shader = graphics3d.surfaceShader('foliage')}) local ok, message = pcall(graphics3d.setWind, foliage, {gusts = 1}) return message").find("Unknown option \"gusts\"."), std::string::npos);
}

TEST_F(SurfaceShaders3DLuaTest, WritesTheBoxesThatKeepTheWaterOut) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local water = graphics3d.newMaterial({shader = graphics3d.surfaceShader('water'), alphaMode = 'blend', softDistance = 1})
        graphics3d.setWaterExclusions(water, {m.obb3d({1, 2, 3}, nil, {0.5, 1, 2}), m.obb3d({0, 0, 0}, nil, {1, 1, 1})})
        local rows = water:get('water_exclusions')
        local count = water:get('water_exclusion_count')
        return string.format('%g %g %g', count.r, rows[1], rows[4])
    )"), "2 2 -2");
    // clang-format on
    EXPECT_NE(lua("local water = graphics3d.newMaterial({shader = graphics3d.surfaceShader('water')}) local boxes = {} for index = 1, 9 do boxes[index] = m.obb3d({0, 0, 0}, nil, {1, 1, 1}) end local ok, message = pcall(graphics3d.setWaterExclusions, water, boxes) return message").find("The water surface cuts away at most 8 boxes, while the list holds 9."), std::string::npos);
    EXPECT_NE(lua("local foliage = graphics3d.newMaterial({shader = graphics3d.surfaceShader('foliage')}) local ok, message = pcall(graphics3d.setWaterExclusions, foliage, {}) return message").find("Only a material with the water surface shader"), std::string::npos);
}

TEST_F(SurfaceShaders3DLuaTest, DrawsBatchesAndMovesTheTimeOfTheWorld) {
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

TEST_F(SurfaceShaders3DLuaTest, FadesOnlySurfacesWithAShaderSoftly) {
    EXPECT_EQ(lua("local particle = graphics3d.newMaterial({shader = graphics3d.surfaceShader('particle'), alphaMode = 'blend', softDistance = 0.5}) return particle.softDistance"), "0.5");
    EXPECT_NE(lua("local ok, message = pcall(graphics3d.newMaterial, {softDistance = 0.5}) return message").find("Only a material with a surface shader and without transmission fades softly"), std::string::npos);
    EXPECT_EQ(lua("local quad = graphics3d.newImpostorMesh() return quad.box.min.y .. ' ' .. quad.box.max.y"), "0.0 1.0");
}

} // namespace haylen::lua::graphics3d
