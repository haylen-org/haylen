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
        })
        local pusher = water.pushers[1]
        return string.format('%s %d %g %g %g %g %g %g %d %g %s', water.material == material, water.waves.waveCount, water.time, water.origin.x, pusher.center.z, pusher.radius, pusher.depth, water.exclusions[1].center.y, water.detailSize, water.foamLife, water.valid)
    )"), "true 1 3 4 6 2 0.1 2 64 4 true");
    EXPECT_EQ(fixture.lua(R"(
        local water = world:addWater({material = material, waves = {{wavelength = 10}}})
        water.spectrum = {windSpeed = 10}
        local windy = string.format('%d %s', water.waves.waveCount, water.time)
        water.waves = m.gerstnerWaves3d({{wavelength = 5}, {wavelength = 7}})
        water.pushers, water.exclusions, water.time = {}, {}, 2
        water.time = nil
        world:remove(water)
        return string.format('%s %d %s %s %d %s', windy, water.waves.waveCount, water.spectrum, water.time, #water.pushers, water.valid)
    )"), "16 nil 2 nil nil 0 false");
    // clang-format on
}

// An app reads whether the device draws the short waves of a wind, and how high they are where it does, which floating bodies do not follow.
TEST_F(Water3DTest, TellsWhatTheDeviceDrawsOfAWind) {
    EXPECT_EQ(fixture.lua("local water = world:addWater({material = material, spectrum = m.waveSpectrum3d()}) local detail = water:support().detail return tostring((detail.state == 'supported') == (water.detailHeight > 0) and (detail.state == 'supported') == (detail.reason == ''))"), "true");
}

TEST_F(Water3DTest, RefusesWhatIsNotWater) {
    EXPECT_NE(fixture.lua("world:addWater({})").find("The water of a world needs its \"material\", whose surfaces it moves."), std::string::npos);
    EXPECT_NE(fixture.lua("world:addWater({material = graphics3d.newMaterial()})").find("needs a material with the water surface shader"), std::string::npos);
    EXPECT_NE(fixture.lua("world:addWater({material = material, waves = {{}}, spectrum = {}})").find("takes \"waves\" or a \"spectrum\""), std::string::npos);
    EXPECT_NE(fixture.lua("local boxes = {} for index = 1, 9 do boxes[index] = m.obb3d({0, 0, 0}, nil, {1, 1, 1}) end world:addWater({material = material, exclusions = boxes})").find("The water surface cuts away at most 8 boxes, while the list holds 9."), std::string::npos);
    EXPECT_NE(fixture.lua("world:addWater({material = material, waters = 1})").find("Unknown option \"waters\"."), std::string::npos);
}

} // namespace haylen::lua::graphics3d
