#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Adds water to a render world of `haylen.graphics3d` from Lua on the headless engine.
class Water3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            graphics3d = require('haylen.graphics3d')
            world = graphics3d.renderWorld(require('haylen.nodes').newWorld())
            material = graphics3d.newMaterial({preset = 'water'})
        )");
        // clang-format on
    }

    test::LuaFixture fixture;
};

TEST_F(Water3DTest, KeepsWhatItsOptionsAndItsPropertiesSay) {
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local water = world:addWater({
            material = material,
            waves = {{direction = {1, 0}, wavelength = 10, amplitude = 0.5}},
            time = 3,
            origin = m.dvec3(4, 0, 0),
            pushers = {{center = m.vec3(5, 0, 6), radius = 2}},
            exclusions = {m.obb3d({1, 2, 3}, nil, {0.5, 1, 2})},
            detailSize = 64,
            foamLife = 4,
            flow = {velocity = {1, 0}, map = {0, 0, 0, 2, 0, 0, 0, 1}, columns = 2, center = {1, 0, 2}, size = {8, 4}},
            wakeSize = 128,
            wakeArea = 12,
            wakeLife = 3,
            wakeCenter = m.vec3(7, 0, 0),
            level = 2,
            reflections = 'planar',
            reflectionScale = 0.25,
            reflectionLayers = 3,
            caustics = true,
            causticsSize = 128,
            causticsArea = 9,
            causticsDepth = 5,
            underwater = false,
        })
        local pusher = water.pushers[1]
        return string.format('%s %d %g %g %g %g %g %g %d %g %s', water.material == material, water.waves.waveCount, water.time, water.origin.x, pusher.center.z, pusher.radius, pusher.depth, water.exclusions[1].center.y, water.detailSize, water.foamLife, water.valid)
            .. string.format(' %g %g %d %g %g %d %g %g %g', water.flow.velocity.x, water.flow.map[4], water.flow.columns, water.flow.center.z, water.flow.size.y, water.wakeSize, water.wakeArea, water.wakeLife, water.wakeCenter.x)
            .. string.format(' %g %s %g %d', water.level, water.reflections, water.reflectionScale, water.reflectionLayers)
            .. string.format(' %s %d %g %g %s', water.caustics, water.causticsSize, water.causticsArea, water.causticsDepth, water.underwater)
    )"), "true 1 3 4 6 2 0.1 2 64 4 true 1 2 2 2 4 128 12 3 7 2 planar 0.25 3 true 128 9 5 false");
    EXPECT_EQ(fixture.lua(R"(
        local water = world:addWater({material = material, waves = {{wavelength = 10}}})
        water.spectrum = {windSpeed = 10}
        local windy = string.format('%d %s', water.waves.waveCount, water.time)
        water.waves = m.gerstnerWaves3d({{wavelength = 5}, {wavelength = 7}})
        water.pushers, water.exclusions, water.time = {}, {}, 2
        water.time = nil
        water.flow = {velocity = {0, 3}}
        water.wakeCenter = {1, 0, 0}
        water.wakeCenter = nil
        world:remove(water)
        return string.format('%s %d %s %s %d %s %g %s %s', windy, water.waves.waveCount, water.spectrum, water.time, #water.pushers, water.valid, water.flow.velocity.y, water.flow.map, water.wakeCenter)
    )"), "16 nil 2 nil nil 0 false 3 nil nil");
    // clang-format on
}

// Only water that transmits light searches the screen for its reflections, so other water says why it mirrors the sky alone.
TEST_F(Water3DTest, TellsWhyTheWaterMirrorsTheSkyAlone) {
    EXPECT_EQ(fixture.lua("water = world:addWater({material = material}) return water:support().reflections.state"), "supported");
    EXPECT_EQ(fixture.lua("water.reflections = 'screen' local reflections = water:support().reflections return reflections.state .. ' ' .. tostring(reflections.reason:find('only a material with a \"transmission\" above 0', 1, true) ~= nil)"), "unsupported true");
}

// An app reads whether the device draws the wakes and the short waves of a wind, and how high those are where it does, which floating bodies do not follow.
TEST_F(Water3DTest, TellsWhatTheDeviceDrawsOfTheWater) {
    EXPECT_EQ(fixture.lua("local water = world:addWater({material = material, spectrum = m.waveSpectrum3d()}) local detail = water:support().detail return tostring((detail.state == 'supported') == (water.detailHeight > 0) and (detail.state == 'supported') == (detail.reason == ''))"), "true");
    EXPECT_EQ(fixture.lua("local wake = world:addWater({material = material}):support().wake return tostring((wake.state == 'supported') == (wake.reason == ''))"), "true");
}

TEST_F(Water3DTest, RefusesWhatIsNotWater) {
    EXPECT_NE(fixture.lua("world:addWater({})").find("The water of a world needs its \"material\", whose surfaces it moves."), std::string::npos);
    EXPECT_NE(fixture.lua("world:addWater({material = graphics3d.newMaterial()})").find("needs a material with the water surface shader"), std::string::npos);
    EXPECT_NE(fixture.lua("world:addWater({material = material, waves = {{}}, spectrum = {}})").find("takes \"waves\" or a \"spectrum\""), std::string::npos);
    EXPECT_NE(fixture.lua("local boxes = {} for index = 1, 9 do boxes[index] = m.obb3d({0, 0, 0}, nil, {1, 1, 1}) end world:addWater({material = material, exclusions = boxes})").find("The water surface cuts away at most 8 boxes, while the list holds 9."), std::string::npos);
    EXPECT_NE(fixture.lua("world:addWater({material = material, wakeSize = 100})").find("The \"wakeSize\" of the water is 128, 256 or 512 texels, or 0 for water without wakes, not 100."), std::string::npos);
    EXPECT_NE(fixture.lua("world:addWater({material = material, flow = {map = {1, 2, 3}, columns = 1, size = {1, 1}}})").find("takes two numbers for each place"), std::string::npos);
    EXPECT_NE(fixture.lua("world:addWater({material = material, flow = {map = {1, 2, 3, 4, 5, 6}, columns = 2, size = {1, 1}}})").find("a map holds finite velocities that fill rows of \"columns\" each"), std::string::npos);
    EXPECT_NE(fixture.lua("world:addWater({material = material, reflectionScale = 2})").find("The \"reflectionScale\" of the water must be a number from 0.1 to 1."), std::string::npos);
    EXPECT_NE(fixture.lua("world:addWater({material = material, causticsSize = 100})").find("The \"causticsSize\" of the water is 128, 256 or 512 texels, not 100."), std::string::npos);
    EXPECT_NE(fixture.lua("world:addWater({material = material, waters = 1})").find("Unknown option \"waters\"."), std::string::npos);
}

} // namespace haylen::lua::graphics3d
