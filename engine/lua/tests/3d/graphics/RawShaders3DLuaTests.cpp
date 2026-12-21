#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "support/LuaFixture.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::lua::graphics3d {

// Runs the raw shaders of 3D from Lua on the headless engine: materials that take them with their uniforms and textures, and the sentences of the options they refuse.
class RawShaders3DLuaTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            assets = require('haylen.assets')
            graphics = require('haylen.graphics')
            graphics3d = require('haylen.graphics3d')
            mesh = graphics3d.newMesh({positions = {m.vec3(-1, -1, 0), m.vec3(1, -1, 0), m.vec3(0, 1, 0)}, normals = {m.vec3(0, 0, 1), m.vec3(0, 0, 1), m.vec3(0, 0, 1)}, uv0 = {m.vec2(0, 1), m.vec2(1, 1), m.vec2(0.5, 0)}, indices = {1, 2, 3}})
            nodesWorld = require('haylen.nodes').newWorld()
            world = graphics3d.renderWorld(nodesWorld)
            camera = graphics3d.newCamera({position = m.vec3(0, 0, 4)})
        )");
        // clang-format on
        ASSERT_TRUE(fixture.readShaders3D());
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // The package holds the raw shader of the test data.
    [[nodiscard]] static std::map<std::string, std::string> getFiles() {
        const std::vector<std::uint8_t>& pattern = test::MaterialShaders::rawPattern();
        return {{"content/shaders/raw-pattern.shader", std::string(pattern.begin(), pattern.end())}};
    }

    test::LuaFixture fixture{getFiles()};
};

TEST_F(RawShaders3DLuaTest, GivesAMaterialARawShaderWithItsUniformsAndTextures) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local pattern = graphics3d.newMaterial({model = 'unlit', shader = assets.shader('shaders/raw-pattern.shader')})
        pattern:set('test_tint', {1, 0.5, 0, 1})
        pattern:set('test_push', {2, 0, 0, 0})
        pattern:set('test_texture', graphics.newTexture(1, 1, {fill = '#FFFFFFFF'}))
        world:add({mesh = mesh, materials = {pattern}})
        require('haylen.scene').push({render = function() graphics3d.render(world, camera) end})
        local tint = pattern:get('test_tint')
        return string.format('%g %g %g %g', tint.g, pattern:get('test_push').r, pattern.alphaCutoff, pattern:get('test_texture') and 1 or 0)
    )"), "0.5 2 0.5 1");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(RawShaders3DLuaTest, AnswersWithClearSentencesForTheOptionsThatARawShaderRefuses) {
    EXPECT_NE(lua("local ok, message = pcall(graphics3d.newMaterial, {shader = assets.shader('shaders/raw-pattern.shader')}) return message").find("The raw shader \"raw-pattern\" draws its color as it is, without the lights of its world. Set the \"model\" of its material to \"unlit\"."), std::string::npos);
    EXPECT_NE(lua("local ok, message = pcall(graphics3d.newMaterial, {model = 'unlit', alphaMode = 'blend', softDistance = 1, shader = assets.shader('shaders/raw-pattern.shader')}) return message").find("The raw shader \"raw-pattern\" reads no depth of its view, so it does not fade softly. Set the \"softDistance\" of its material to 0."), std::string::npos);
}

} // namespace haylen::lua::graphics3d
