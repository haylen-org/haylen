#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::math {

TEST(GerstnerWaves3DLuaTest, SamplesTheSurfaceOfItsWaves) {
    test::LuaFixture fixture;
    fixture.runLua("m = require('haylen.math') waves = m.gerstnerWaves3d({{direction = {1, 0}, wavelength = 10, amplitude = 0.5, steepness = 0}, {direction = {0, 1}, wavelength = 4, amplitude = 0}})");

    EXPECT_EQ(fixture.lua("local height, normal, velocity = waves:sample(m.vec2(2.5, 0), 0) return string.format('%.3f %.3f %.3f', height, normal.y, math.abs(velocity.y))"), "0.500 1.000 0.000");
    EXPECT_EQ(fixture.lua("return string.format('%d %.2f %.3f', waves.waveCount, waves.maxHeight, waves:displacement({2.5, 0}, 0).y)"), "2 0.50 0.500");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(m.gerstnerWaves3d, {{wavelength = 0}}) return message:match('A Gerstner.*')"), "A Gerstner wave needs a direction that is not zero, a wavelength above zero, an amplitude of zero or more, a steepness from 0 to 1 and a finite phase.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(m.gerstnerWaves3d, {{height = 1}}) return message:match('Unknown.*')"), "Unknown option \"height\".");
}

TEST(GerstnerWaves3DLuaTest, SamplesAGridOfTheSurfaceIntoFloatBuffers) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        m = require('haylen.math')
        collections = require('haylen.collections')
        waves = m.gerstnerWaves3d({{direction = {1, 0}, wavelength = 10, amplitude = 0.5, steepness = 0}})
        positions, normals = waves:sampleGrid({columns = 3, rows = 2, x = 1.5, z = -1, step = {1, 2}, time = 0})
        kept = collections.newFloatBuffer(18)
        again = waves:sampleGrid({columns = 3, rows = 2, positions = kept, normals = collections.newFloatBuffer(18)})
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return string.format('%d %d %.2f %.2f %.2f %s', #positions, #normals, positions[1], positions[16], positions[18], tostring(normals[2] > 0.9))"), "18 18 1.50 3.50 1.00 true");
    EXPECT_EQ(fixture.lua("return string.format('%d %.2f', #again, kept[16])"), "18 2.00");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(waves.sampleGrid, waves, {columns = 1, rows = 2}) return message:match('The option.*')"), "The option \"columns\" of a grid of the sea must be a whole number from 2 to 4096.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(waves.sampleGrid, waves, {columns = 3, rows = 2, positions = collections.newFloatBuffer(4)}) return message:match('The buffer.*')"), "The buffer of \"positions\" holds 4 floats, fewer than the 18 of the three for each point of the grid.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(waves.sampleGrid, waves, {columns = 3, rows = 2, depth = 1}) return message:match('Unknown.*')"), "Unknown option \"depth\".");
}

} // namespace haylen::lua::math
