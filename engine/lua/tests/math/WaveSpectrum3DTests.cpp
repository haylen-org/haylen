#include <gtest/gtest.h>

#include "support/LuaFixture.hpp"

namespace haylen::lua::math {

TEST(WaveSpectrum3DTest, GivesThePhysicsTheLongWavesOfAWind) {
    test::LuaFixture fixture;
    fixture.runLua("m = require('haylen.math') sea = m.waveSpectrum3d({direction = m.vec2(0, 1), windSpeed = 12, fetch = 50000, spread = 0.1, choppiness = 0.8, height = 2, seed = 7})");

    EXPECT_EQ(fixture.lua("return string.format('%d %.1f %s %s', sea.waves.waveCount, sea.height, tostring(sea.detailHeight > 0 and sea.detailHeight < 0.5), tostring(sea.detailWavelength > 1))"), "16 2.0 true true");
    EXPECT_EQ(fixture.lua("return tostring(sea.waves:sample(m.vec2(3, 4), 5) == m.waveSpectrum3d({direction = m.vec2(0, 1), windSpeed = 12, fetch = 50000, spread = 0.1, choppiness = 0.8, height = 2, seed = 8}).waves:sample(m.vec2(3, 4), 5))"), "false");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(m.waveSpectrum3d, {windSpeed = 0}) return message:match('The waves.*')"), "The waves of a wind need a direction that is not zero, a wind speed, a fetch and a height above zero, a spread from 0 to 1 and a choppiness from 0 to 2.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(m.waveSpectrum3d, {speed = 1}) return message:match('Unknown.*')"), "Unknown option \"speed\". Did you mean \"seed\"?");
}

} // namespace haylen::lua::math
