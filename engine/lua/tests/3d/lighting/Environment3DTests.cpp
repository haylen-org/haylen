#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::lighting3d {

// Makes environments of 3D from Lua on the headless engine and gives them to worlds and cameras.
class Environment3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            graphics3d = require('haylen.graphics3d')
            lighting3d = require('haylen.lighting3d')
            nodes = require('haylen.nodes')
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(Environment3DTest, TakesItsOptionsAsProperties) {
    // clang-format off
    fixture.runLua(R"(
        environment = lighting3d.newEnvironment({sky = 'procedural', intensity = 2, rotation = 0.5, ambient = 'hemisphere', ambientColor = '#88aaff', groundColor = '#443322',
            procedural = {sunDirection = m.vec3(0, -1, 0), sunIntensity = 32}, background = {blur = 0.25, intensity = 0.5}, resolution = 64})
    )");
    // clang-format on
    EXPECT_EQ(lua("return environment.sky"), "procedural");
    EXPECT_EQ(lua("return environment.ambient"), "hemisphere");
    EXPECT_EQ(lua("return environment.resolution"), "64");
    EXPECT_EQ(lua("return environment.procedural.sunIntensity"), "32.0");
    EXPECT_EQ(lua("return environment.procedural.sunDirection.y"), "-1.0");
    EXPECT_EQ(lua("return environment.background.blur"), "0.25");
    EXPECT_EQ(lua("return environment.background.rotation"), "0.0");
    EXPECT_EQ(lua("return environment.texture"), "nil");

    // A handle of the environment sees what another one sets, and a table of the background takes the defaults for what it leaves out.
    fixture.runLua("local same = environment; same.reflectionIntensity = 0.5; same.background = {rotation = 1}");
    EXPECT_EQ(lua("return environment.reflectionIntensity"), "0.5");
    EXPECT_EQ(lua("return environment.background.blur"), "0.0");
    EXPECT_EQ(lua("return environment.background.rotation"), "1.0");
}

TEST_F(Environment3DTest, LightsWorldsAndCameras) {
    // clang-format off
    fixture.runLua(R"(
        environment = lighting3d.newEnvironment({sky = 'studio'})
        world = graphics3d.renderWorld(nodes.newWorld())
        camera = graphics3d.newCamera({clear = 'environment'})
        world.environment = environment
        camera.environment = lighting3d.newEnvironment({sky = 'debug'})
    )");
    // clang-format on
    EXPECT_EQ(lua("return world.environment == environment"), "true");
    EXPECT_EQ(lua("return camera.environment.sky"), "debug");
    EXPECT_EQ(lua("return camera.clear"), "environment");
    fixture.runLua("world.environment = nil; camera.environment = nil");
    EXPECT_EQ(lua("return world.environment"), "nil");
    EXPECT_EQ(lua("return camera.environment"), "nil");
}

TEST_F(Environment3DTest, RefusesWrongOptions) {
    EXPECT_EQ(lua("local ok, error = pcall(lighting3d.newEnvironment, {sky = 'panorama'}) return error"), "An environment with a panorama sky needs a flat texture of the panorama, twice as wide as it is tall.");
    EXPECT_EQ(lua("local ok, error = pcall(lighting3d.newEnvironment, {resolution = 100}) return error"), "The resolution of an environment must be a power of 2 from 16 to 2048, the side of the faces of the cube that its sky bakes into.");
    EXPECT_EQ(lua("local ok, error = pcall(lighting3d.newEnvironment, {sunIntensity = 2}) return error"), "Unknown option \"sunIntensity\".");
    EXPECT_EQ(lua("local ok, error = pcall(lighting3d.newEnvironment, {background = {fit = 'cover'}}) return error"), "Unknown option \"fit\".");
}

} // namespace haylen::lua::lighting3d
