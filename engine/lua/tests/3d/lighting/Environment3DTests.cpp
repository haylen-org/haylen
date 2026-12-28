#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "support/LuaFixture.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::lua::lighting3d {

// Makes environments of 3D from Lua on the headless engine and gives them to worlds and cameras.
class Environment3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            assets = require('haylen.assets')
            graphics3d = require('haylen.graphics3d')
            lighting3d = require('haylen.lighting3d')
            nodes = require('haylen.nodes')
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // The package holds a sky shader and a post material, which draws no sky.
    [[nodiscard]] static std::map<std::string, std::string> getFiles() {
        const std::vector<std::uint8_t> sky = test::MaterialShaders::read("sky-faces");
        const std::vector<std::uint8_t>& scanlines = test::MaterialShaders::postScanlines();
        return {{"content/shaders/sky.shader", std::string(sky.begin(), sky.end())}, {"content/shaders/scanlines.shader", std::string(scanlines.begin(), scanlines.end())}};
    }

    test::LuaFixture fixture{getFiles()};
};

TEST_F(Environment3DTest, TakesItsOptionsAsProperties) {
    // clang-format off
    fixture.runLua(R"(
        environment = lighting3d.newEnvironment({sky = 'atmosphere', intensity = 2, rotation = m.fromAxisAngle(m.right(), 0.5), ambient = 'hemisphere', ambientColor = '#88aaff', groundColor = '#443322',
            gradient = {zenithColor = '#102030'}, atmosphere = {hazeDensity = 3, seaLevel = -20, dimsLights = false, moonPhases = false, aerialPerspective = false, airScattering = m.vec3(1e-5, 2e-5, 3e-5)}, background = {blur = 0.25, intensity = 0.5}, resolution = 64, starIntensity = 0.5})
    )");
    // clang-format on
    EXPECT_EQ(lua("return environment.sky"), "atmosphere");
    EXPECT_EQ(lua("return environment.ambient"), "hemisphere");
    EXPECT_EQ(lua("return environment.resolution"), "64");
    EXPECT_EQ(lua("return environment.atmosphere.hazeDensity .. ' ' .. environment.atmosphere.airDensity .. ' ' .. environment.atmosphere.seaLevel .. ' ' .. tostring(environment.atmosphere.dimsLights) .. ' ' .. tostring(environment.atmosphere.moonPhases) .. ' ' .. tostring(environment.atmosphere.aerialPerspective) .. ' ' .. environment.starIntensity"), "3.0 1.0 -20.0 false false false 0.5");
    EXPECT_EQ(lua("return math.abs(environment.atmosphere.airScattering.y - 2e-5) < 1e-9"), "true");
    EXPECT_EQ(lua("return math.abs(environment.gradient.zenithColor.r - 16 / 255) < 1e-5"), "true");
    EXPECT_NE(lua("environment.atmosphere = {hazeAnisotropy = 1}").find("atmosphere"), std::string::npos);
    EXPECT_EQ(lua("return environment.background.blur"), "0.25");
    EXPECT_EQ(lua("return math.abs(environment.rotation.x - math.sin(0.25)) < 1e-5"), "true");
    EXPECT_EQ(lua("return environment.background.rotation.w"), "1.0");
    EXPECT_EQ(lua("return environment.texture"), "nil");
    EXPECT_EQ(lua("return environment.faces"), "nil");

    // A handle of the environment sees what another one sets, and a table of the background takes the defaults for what it leaves out.
    fixture.runLua("local same = environment; same.reflectionIntensity = 0.5; same.background = {rotation = m.fromAxisAngle(m.up(), 1)}");
    EXPECT_EQ(lua("return environment.reflectionIntensity"), "0.5");
    EXPECT_EQ(lua("return environment.background.blur"), "0.0");
    EXPECT_EQ(lua("return math.abs(environment.background.rotation.y - math.sin(0.5)) < 1e-5"), "true");
    EXPECT_NE(lua("environment.rotation = m.quat(1, 0, 0, 1)").find("The rotation of an environment and the rotation of its background must be quaternions of length one."), std::string::npos);

    // The ground of the background reads back with its defaults, and a sky whose ground is far away refuses it.
    fixture.runLua("environment.sky = 'studio' environment.background = {ground = {center = m.vec3(1, 0, 2), height = 3}}");
    EXPECT_EQ(lua("local ground = environment.background.ground return ground.center.z .. ' ' .. ground.radius .. ' ' .. ground.height"), "2.0 50.0 3.0");
    EXPECT_NE(lua("environment.sky = 'atmosphere'").find("lies on no ground"), std::string::npos);
    fixture.runLua("environment.background = nil environment.sky = 'atmosphere'");
    EXPECT_EQ(lua("return environment.background.ground"), "nil");

    // The layers of clouds read back with their defaults and leave with `nil`.
    fixture.runLua("environment.clouds = {{coverage = 0.75, wind = m.vec2(5, -2)}, {height = 6000, thickness = 1500, erosion = 0.25}}");
    EXPECT_EQ(lua("local first, second = environment.clouds[1], environment.clouds[2] return #environment.clouds .. ' ' .. first.coverage .. ' ' .. first.wind.y .. ' ' .. first.height .. ' ' .. second.height .. ' ' .. second.shadow .. ' ' .. first.thickness .. ' ' .. second.thickness .. ' ' .. second.erosion"), "2 0.75 -2.0 2000.0 6000.0 1.0 0.0 1500.0 0.25");
    EXPECT_NE(lua("environment.clouds = {{}, {}, {}}").find("The clouds of an environment need a list of one or two layers"), std::string::npos);
    EXPECT_NE(lua("environment.clouds = {{cover = 1}}").find("Unknown option \"cover\"."), std::string::npos);
    fixture.runLua("environment.clouds = nil");
    EXPECT_EQ(lua("return environment.clouds"), "nil");

    // The ambient light of nine harmonics, such as the light of a room that a runtime of augmented reality estimates, holds every harmonic and refuses a list of another length.
    fixture.runLua("local harmonics = {} for index = 1, 9 do harmonics[index] = m.vec3(index, 0, 0) end environment.ambientHarmonics = harmonics environment.ambient = 'harmonics'");
    EXPECT_EQ(lua("return environment.ambient .. ' ' .. #environment.ambientHarmonics .. ' ' .. environment.ambientHarmonics[9].x .. ' ' .. lighting3d.newEnvironment().ambientHarmonics[1].x"), "harmonics 9 9.0 0.0");
    EXPECT_NE(lua("environment.ambientHarmonics = {m.vec3(1, 0, 0)}").find("The ambient harmonics of an environment need a list of nine vectors"), std::string::npos);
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

// The `environment3d` component of a 3D node gives the render world of its tree its environment while the node is on, turned with the node, and a world turns a sky it shares apart from other worlds.
TEST_F(Environment3DTest, LightsTheWorldOfTheTreeOfItsComponent) {
    // clang-format off
    fixture.runLua(R"(
        nodes3d = require('haylen.nodes3d')
        nodesWorld = nodes.newWorld()
        world = graphics3d.renderWorld(nodesWorld)
        environment = lighting3d.newEnvironment({sky = 'studio'})
        holder = nodes3d.tree(nodesWorld):add({rotation = m.fromAxisAngle(m.right(), 0.25)})
        graphics3d.setEnvironment(holder:addComponent('environment3d'), environment)
    )");
    // clang-format on
    EXPECT_EQ(lua("return world.environment"), "nil");
    fixture.frames(1);
    EXPECT_EQ(lua("return world.environment == environment"), "true");
    EXPECT_EQ(lua("return math.abs(world.environmentRotation.x - math.sin(0.125)) < 1e-5"), "true");
    EXPECT_EQ(lua("return graphics3d.environment(holder:component('environment3d')) == environment"), "true");

    fixture.runLua("holder.enabled = false");
    fixture.frames(1);
    EXPECT_EQ(lua("return world.environment"), "nil");
    EXPECT_EQ(lua("return world.environmentRotation.w"), "1.0");
    EXPECT_NE(lua("graphics3d.setEnvironment(holder:addComponent('mesh3d'), environment)").find("An environment of a node needs a component of the type \"environment3d\"."), std::string::npos);
    EXPECT_NE(lua("world.environmentRotation = m.quat(1, 0, 0, 1)").find("The environment rotation of a render world must be a quaternion of length one."), std::string::npos);
}

// A sky shader keeps its values by their names, as options, as properties and through its methods, and another shader starts without them.
TEST_F(Environment3DTest, KeepsTheValuesOfASkyShader) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        sky = lighting3d.newEnvironment({sky = 'shader', shader = assets.shader('shaders/sky.shader'), values = {brightness = {0.5, 0, 0, 1}}, lightInterval = 2})
        local first = sky:get('brightness').r
        sky:set('brightness', {0.25, 0, 0, 1})
        local second = sky.brightness.r
        sky.sky = 'color'
        sky.shader = nil
        return string.format('%s %g %g %g %s', sky.sky, first, second, sky.lightInterval, tostring(sky.shader))
    )"), "color 0.5 0.25 2 nil");
    // clang-format on
}

TEST_F(Environment3DTest, RefusesWrongOptions) {
    EXPECT_EQ(lua("local ok, error = pcall(lighting3d.newEnvironment, {sky = 'shader'}) return error"), "An environment with the sky of a shader needs the shader of the sky.");
    EXPECT_EQ(lua("local ok, error = pcall(lighting3d.newEnvironment, {sky = 'shader', shader = assets.shader('shaders/scanlines.shader')}) return error"), "The shader \"post-scanlines\" draws no sky. Compile it from a source that includes \"haylen/3d/sky3d.glsl\".");
    EXPECT_EQ(lua("local ok, error = pcall(lighting3d.newEnvironment, {values = {cover = 1}}) return error"), "The \"values\" of an environment belong to its sky shader. Give it one with the option \"shader\".");
    EXPECT_EQ(lua("local ok, error = pcall(lighting3d.newEnvironment, {lightInterval = -1}) return error"), "The light interval of an environment must be a finite number of seconds of at least 0.");
    EXPECT_EQ(lua("local ok, error = pcall(lighting3d.newEnvironment, {sky = 'panorama'}) return error"), "An environment with a panorama sky needs a flat texture of the panorama, twice as wide as it is tall.");
    EXPECT_EQ(lua("local ok, error = pcall(lighting3d.newEnvironment, {sky = 'faces'}) return error"), "An environment with a sky of faces needs six square flat textures of one size, the faces +X, -X, +Y, -Y, +Z and -Z.");
    EXPECT_EQ(lua("local ok, error = pcall(lighting3d.newEnvironment, {faces = {}}) return error"), "The faces of an environment need a list of six textures, the faces +X, -X, +Y, -Y, +Z and -Z.");
    EXPECT_EQ(lua("local ok, error = pcall(lighting3d.newEnvironment, {resolution = 100}) return error"), "The resolution of an environment must be a power of 2 from 16 to 2048, the side of the faces of the cube that its sky bakes into.");
    EXPECT_EQ(lua("local ok, error = pcall(lighting3d.newEnvironment, {sunIntensity = 2}) return error"), "Unknown option \"sunIntensity\". Did you mean \"intensity\"?");
    EXPECT_EQ(lua("local ok, error = pcall(lighting3d.newEnvironment, {background = {fit = 'cover'}}) return error"), "Unknown option \"fit\".");
}

// A script asks a moment where its sun, its moon and its stars stand without any node, and the component of a node turns the sun of its world by the same numbers.
TEST_F(Environment3DTest, TellsWhereTheSunTheMoonAndTheStarsStand) {
    // clang-format off
    fixture.runLua(R"(
        time = lighting3d.timeOfDay({day = 172, latitude = math.rad(40)})
        world = nodes.newWorld()
        tree = require('haylen.nodes3d').tree(world)
        sun = tree:add({})
        sun:addComponent('light3d', {skyBody = 'sun'})
        sky = tree:add({})
        clock = sky:addComponent('timeOfDay3d', {day = 172, latitude = math.rad(40), dayLength = 0})
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(lua("return math.abs(math.deg(math.asin(-time.sunDirection.y)) - 73.4) < 0.2"), "true");
    EXPECT_EQ(lua("return (sun.worldRotation:rotate(m.forward()) - time.sunDirection):length() < 1e-3"), "true");
    EXPECT_EQ(lua("return (sky.worldRotation:rotate(m.up()) - time.starRotation:rotate(m.up())):length() < 1e-3"), "true");
    fixture.runLua("noon = time.moonDirection time.hour = 18");
    EXPECT_EQ(lua("return time.hour .. ' ' .. tostring((time.moonDirection - noon):length() > 1)"), "18.0 true");
    EXPECT_NE(lua("time.latitude = 2").find("The latitude of a time of day must be from -pi / 2, the south pole, to pi / 2, the north pole."), std::string::npos);
    EXPECT_NE(lua("lighting3d.timeOfDay({minute = 3})").find("Unknown option \"minute\"."), std::string::npos);
    EXPECT_NE(lua("clock:set('dayLength', -1)").find("The length of the day"), std::string::npos);
}

} // namespace haylen::lua::lighting3d
