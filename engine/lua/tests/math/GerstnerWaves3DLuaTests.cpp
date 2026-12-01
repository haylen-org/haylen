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

} // namespace haylen::lua::math
