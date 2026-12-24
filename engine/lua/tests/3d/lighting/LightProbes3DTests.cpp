#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::lighting3d {

// Makes the light of light probes from Lua on the headless engine and reads it back.
class LightProbes3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            lighting3d = require('haylen.lighting3d')
            collections = require('haylen.collections')
            function f(...) local parts = {} for index, value in ipairs({...}) do parts[index] = string.format('%.2f', value) end return table.concat(parts, ' ') end
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

// Light from the six sides of a point lights a surface that faces one of them by that side most, and a copy of the harmonics adds its light by a share.
TEST_F(LightProbes3DTest, HarmonicsGatherLightAndLightSurfaces) {
    // clang-format off
    fixture.runLua(R"(
        sky = lighting3d.newLightHarmonics()
        for _, side in ipairs({m.vec3(1, 0, 0), m.vec3(-1, 0, 0), m.vec3(0, 1, 0), m.vec3(0, -1, 0), m.vec3(0, 0, 1), m.vec3(0, 0, -1)}) do
            sky:addLight(side, m.vec3(1, 1, 1), 4 * math.pi / 6)
        end
        lamp = lighting3d.newLightHarmonics()
        lamp:addLight(m.vec3(0, 3, 0), m.vec3(2, 0, 0), 0.5)
        both = lighting3d.newLightHarmonics(sky.colors)
        both:add(lamp, 0.5)
    )");
    // clang-format on
    EXPECT_EQ(lua("return f(sky:illuminance(m.vec3(0, 1, 0)).x / math.pi)"), "1.00");
    EXPECT_EQ(lua("return tostring(lamp:illuminance(m.vec3(0, 2, 0)).x > 0.9) .. ' ' .. tostring(lamp:illuminance(m.vec3(0, -1, 0)).x < 0.2) .. ' ' .. f(lamp:illuminance(m.vec3(0, 1, 0)).y)"), "true true 0.00");
    EXPECT_EQ(lua("local up = m.vec3(0, 1, 0) return f(math.abs(both:illuminance(up).x - sky:illuminance(up).x - lamp:illuminance(up).x * 0.5)) .. ' ' .. tostring(both == sky) .. ' ' .. tostring(lighting3d.newLightHarmonics(sky.colors) == sky)"), "0.00 false true");
    EXPECT_NE(lua("lighting3d.newLightHarmonics({m.vec3(1, 0, 0)})").find("The harmonics of a light need a list of nine colors, one for each harmonic of the first three bands."), std::string::npos);
}

// The probes take their light as a list of harmonics or as the numbers of a buffer, which they give back in the same order, and a place between them takes their blend by their weights.
TEST_F(LightProbes3DTest, ProbesTakeTheirLightFromAListOrABuffer) {
    // clang-format off
    fixture.runLua(R"(
        numbers = collections.newFloatBuffer(8 * 27)
        light = {}
        for probe = 0, 7 do
            numbers[probe * 27 + 1] = probe % 2
            light[probe + 1] = lighting3d.newLightHarmonics()
        end
        probes = lighting3d.newLightProbes({counts = {2, 2, 2}, harmonics = numbers})
        dark = lighting3d.newLightProbes({counts = {2, 2, 2}, harmonics = light, weights = {1, 1, 1, 1, 1, 1, 1, 0}})
    )");
    // clang-format on
    EXPECT_EQ(lua("return f(probes.counts.x, probes:harmonics()[27 + 1], probes:harmonics()[2 * 27 + 1], probes:sample(m.vec3(0.25, 0.5, 0.5)).colors[1].x, probes.weights[8], dark.weights[8])"), "2.00 1.00 0.00 0.25 1.00 0.00");
    EXPECT_NE(lua("lighting3d.newLightProbes({counts = {2, 2, 3}, harmonics = numbers})").find("A grid of 2 by 2 by 3 probes takes the light of 12 probes, not of 8."), std::string::npos);
    EXPECT_NE(lua("lighting3d.newLightProbes({counts = {2, 2, 2}, harmonics = collections.newFloatBuffer(30)})").find("A buffer of the light of probes holds 27 numbers for each probe, three for each of its nine harmonics."), std::string::npos);
    EXPECT_NE(lua("lighting3d.newLightProbes({count = 2})").find("Unknown option \"count\"."), std::string::npos);
}

TEST_F(LightProbes3DTest, AWorldTellsTheBakedLightAtAPoint) {
    // clang-format off
    fixture.runLua(R"(
        world = require('haylen.graphics3d').renderWorld(require('haylen.nodes').newWorld())
        numbers = collections.newFloatBuffer(8 * 27)
        for probe = 0, 7 do
            numbers[probe * 27 + 3 * 3 + 1] = 1
        end
        world:addLightProbeGrid({size = m.vec3(2, 2, 2), blendDistance = 1, layers = 2, probes = lighting3d.newLightProbes({harmonics = numbers}), rotation = m.fromAxisAngle(m.vec3(0, 1, 0), math.pi / 2)})
        seen = world:sampleLightProbes(m.vec3(1.5, 0, 0))
    )");
    // clang-format on
    EXPECT_EQ(lua("return f(seen.share, seen.light.colors[3].x, math.abs(seen.light.colors[4].x)) .. ' ' .. tostring(seen.complete)"), "0.50 -0.50 0.00 true");
    EXPECT_EQ(lua("return f(world:sampleLightProbes(m.vec3(0, 0, 0), {layers = 1}).share)"), "0.00");
    EXPECT_EQ(lua("return f(seen.light:rotated(m.fromAxisAngle(m.vec3(0, 1, 0), -math.pi / 2)).colors[4].x)"), "0.50");
}

TEST_F(LightProbes3DTest, AProfileKeepsTheSharesThatItIsMadeOf) {
    // clang-format off
    fixture.runLua(R"(
        samples = {}
        for index = 1, 1024 do samples[index] = index <= 512 and 1 or 0 end
        profile = lighting3d.newLightProfileFromSamples({peakIntensity = 800, samples = samples})
        copy = lighting3d.newLightProfileFromSamples({peakIntensity = 800, samples = profile:samples()})
    )");
    // clang-format on
    EXPECT_EQ(lua("return f(profile.peakIntensity, copy:sample(0, 0), copy:sample(math.pi, 0))"), "800.00 1.00 0.00");
    EXPECT_NE(lua("lighting3d.newLightProfileFromSamples({peakIntensity = 1, samples = {1}})").find("A light profile holds 1024 shares, 16 angles around its direction for each of 64 angles from it, and not 1."), std::string::npos);
}

} // namespace haylen::lua::lighting3d
