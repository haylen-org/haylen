#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "support/LuaFixture.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::lua::graphics3d {

// Runs the effect materials of 3D from Lua on the headless engine: their values, the camera that takes one by its name, and the sentences of what they refuse.
class EffectMaterial3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            graphics3d = require('haylen.graphics3d')
            corners = require('haylen.assets').shader('shaders/effect-corners.shader')
            world = graphics3d.renderWorld(require('haylen.nodes').newWorld())
            world:add({mesh = graphics3d.newMesh(graphics3d.primitives.box()), materials = {graphics3d.newMaterial()}})
            camera = graphics3d.newCamera({position = m.vec3(0, 1, 4)})
        )");
        // clang-format on
        ASSERT_TRUE(fixture.readShaders3D());
    }

    [[nodiscard]] static std::map<std::string, std::string> getFiles() {
        const std::vector<std::uint8_t> corners = test::MaterialShaders::read("effect-corners");
        return {{"content/shaders/effect-corners.shader", std::string(corners.begin(), corners.end())}};
    }

    test::LuaFixture fixture{getFiles()};
};

TEST_F(EffectMaterial3DTest, MeasuresTheLightOfTheScreenOfACameraThatTakesItByItsName) {
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        material = graphics3d.newEffectMaterial(corners, {output = 'occlusion', passes = {{scale = 2}}, denoise = {spatialPasses = 1}, radius = 0.5, strength = 1})
        graphics3d.addEffect('corners', material)
        camera.effects = {'corners'}
        require('haylen.scene').push({render = function() graphics3d.render(world, camera) end})
        material.radius = 0.75
        return string.format('%.2f %s %s', material:get('radius'), material.shader == corners, material:support().state)
    )"), "0.75 true supported");
    // clang-format on
    fixture.frames(4);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(EffectMaterial3DTest, AnswersWithClearSentencesForWhatItRefuses) {
    EXPECT_NE(fixture.lua("local ok, message = pcall(graphics3d.newEffectMaterial, corners, {denoise = {history = 2}}) return message").find("The history of a denoiser must be a share from 0 to 0.98 of the light that each frame keeps."), std::string::npos);
    EXPECT_NE(fixture.lua("local ok, message = pcall(graphics3d.newEffectMaterial, corners, {denoise = {blur = 2}}) return message").find("Unknown option \"blur\"."), std::string::npos);
}

} // namespace haylen::lua::graphics3d
