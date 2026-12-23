#include <gtest/gtest.h>

#include <format>
#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Makes volumes of `haylen.graphics3d` from Lua and adds them to a render world on the headless engine.
class Volume3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            graphics3d = require('haylen.graphics3d')
            world = graphics3d.renderWorld(require('haylen.nodes').newWorld())
            data = graphics3d.newVolumeData({width = 2, height = 2, depth = 2, values = {0, 1, 2, 3, 4, 5, 6, 7}})
        )");
        // clang-format on
    }

    test::LuaFixture fixture;
};

TEST_F(Volume3DTest, KeepsWhatItsOptionsAndItsPropertiesSay) {
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local volume = world:addVolume({
            data = data,
            size = {1, 2, 3},
            transfer = {{value = 0.25, color = {1, 0, 0, 0}}, {value = 0.75, color = {0, 1, 0, 1}}},
            window = {1, 5},
            density = 4,
            color = {0.5, 1, 1, 1},
            emission = 2,
            noise = {amount = 0.5, frequency = 3, speed = {0, 1, 0}, octaves = 2, gain = 0.25, seed = 9},
            crop = m.box3d({0, 0, 0}, {1, 0.5, 1}),
            stepSize = 0.5,
            maxSteps = 100,
            lit = false,
            toneMapped = false,
            fog = false,
            renderOrder = 3,
            layers = 5,
            receivesShadows = false,
            visible = false,
            pickable = true,
            transform = m.mat4(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 7, 0, 0, 1),
        })
        local second, noise = volume.transfer[2], volume.noise
        return string.format('%s %g %d %g %g %g %g %g %g', volume.data == data, volume.size.z, #volume.transfer, second.value, second.color.g, volume.window[2], volume.density, volume.color.r, volume.emission)
            .. string.format(' %g %g %g %d %g %d', noise.amount, noise.frequency, noise.speed.y, noise.octaves, noise.gain, noise.seed)
            .. string.format(' %g %g %d %s %s %s %d %d', volume.crop.max.y, volume.stepSize, volume.maxSteps, volume.lit, volume.toneMapped, volume.fog, volume.renderOrder, volume.layers)
            .. string.format(' %s %s %s %g', volume.receivesShadows, volume.visible, volume.pickable, volume.transform:translation().x)
    )"), "true 3 2 0.75 1 5 4 0.5 2 0.5 3 1 2 0.25 9 0.5 0.5 100 false false false 3 5 false false true 7");
    EXPECT_EQ(fixture.lua(R"(
        local volume = world:addVolume({data = data, size = {2, 2, 2}})
        volume.size, volume.window, volume.density, volume.transfer, volume.noise = nil, {2, 3}, 5, {{value = 0.5}}, {amount = 1}
        volume.crop = m.box3d({0, 0, 0}, {0.5, 1, 1})
        volume.data = graphics3d.newVolumeData({width = 4, height = 2, depth = 1, bytes = string.rep('\255', 8)})
        local shown = string.format('%g %g %g %g %d %g %g %d %s', volume.size.x, volume.size.y, volume.window[1], volume.density, #volume.transfer, volume.noise.amount, volume.crop.max.x, volume.data.width, volume.valid)
        world:remove(volume)
        return shown .. ' ' .. tostring(volume.valid) .. ' ' .. volume:support().pathTracing.state .. ' ' .. volume:support().castShadows.state
    )"), "1 0.5 2 5 1 1 0.5 4 true false fallback unsupported");
    // clang-format on
}

// The values run along x first, and a change reaches the box that it names, from a list and from a float buffer alike.
TEST_F(Volume3DTest, ReadsAndChangesTheValuesOfItsData) {
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local range = data.range
        local first = string.format('%s %d %d %d %g %g %g %g', data.format, data.width, data.height, data.depth, range[1], range[2], data:sample({1, 0, 0}), data:sample({0.5, 0.5, 0.5}))
        data:update({x = 1, y = 1, z = 1, values = {9}})
        data:update({z = 0, depth = 1, values = require('haylen.collections').newFloatBuffer(4, 8)})
        return string.format('%s %g %g %g', first, data.range[2], data:sample({1, 1, 1}), data:sample({0, 0, 0}))
    )"), "half 2 2 2 0 7 1 3.5 9 9 8");
    // clang-format on
}

TEST_F(Volume3DTest, MakesValuesOnAWorker) {
    // clang-format off
    fixture.runLua(R"(
        require('async').spawn(function()
            made = graphics3d.newVolumeDataAsync({width = 1, height = 1, depth = 2, bytes = '\0\255'}):await()
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return made ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return made.format .. ' ' .. made.range[2]"), "byte 1.0");
}

TEST_F(Volume3DTest, RefusesWhatNoVolumeCanShow) {
    EXPECT_NE(fixture.lua("world:addVolume({})").find("A volume needs its values in \"data\""), std::string::npos);
    EXPECT_NE(fixture.lua("world:addVolume({data = data, transfer = {{value = 0.5}, {value = 0.2}}})").find("must run from 0 to 1 in their order"), std::string::npos);
    EXPECT_NE(fixture.lua("world:addVolume({data = data, window = {1, 1}})").find("the second one above the first"), std::string::npos);
    EXPECT_NE(fixture.lua("world:addVolume({data = data, crop = m.box3d({0, 0, 0}, {2, 1, 1})})").find("The crop of a volume is a box inside the one from 0 to 1"), std::string::npos);
    EXPECT_NE(fixture.lua("graphics3d.newVolumeData({width = 2, height = 2, depth = 2})").find("A volume needs either its \"values\""), std::string::npos);
    for (const char* place : {"x = 1, width = 2", "x = -2147483648", "x = 2147483647", "z = -1"}) {
        EXPECT_NE(fixture.lua(std::format("data:update({{{}, values = {{1, 2}}}})", place)).find("reaches past"), std::string::npos) << place;
    }
}

} // namespace haylen::lua::graphics3d
