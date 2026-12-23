#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "support/LuaFixture.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::lua::graphics3d {

// Runs the antialiasing materials of 3D from Lua on the headless engine: their values, the camera that takes one by its name, and the sentences of what they refuse.
class AntialiasingMaterial3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            graphics3d = require('haylen.graphics3d')
            gather = require('haylen.assets').shader('shaders/antialiasing-gather.shader')
            world = graphics3d.renderWorld(require('haylen.nodes').newWorld())
            world:add({mesh = graphics3d.newMesh(graphics3d.primitives.box()), materials = {graphics3d.newMaterial()}})
            camera = graphics3d.newCamera({position = m.vec3(0, 1, 4)})
        )");
        // clang-format on
        ASSERT_TRUE(fixture.readShaders3D());
    }

    [[nodiscard]] static std::map<std::string, std::string> getFiles() {
        const std::vector<std::uint8_t> gather = test::MaterialShaders::read("antialiasing-gather");
        return {{"content/shaders/antialiasing-gather.shader", std::string(gather.begin(), gather.end())}};
    }

    test::LuaFixture fixture{getFiles()};
};

TEST_F(AntialiasingMaterial3DTest, SmoothsTheViewOfACameraThatTakesItByItsName) {
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        material = graphics3d.newAntialiasingMaterial(gather, {jitter = {m.vec2(-0.25, 0.25), m.vec2(0.25, -0.25)}, feedback = 0.8})
        graphics3d.addAntialiasing('gather', material)
        camera.antialiasing = 'gather'
        require('haylen.scene').push({render = function() graphics3d.render(world, camera) end})
        material.feedback = 0.9
        return string.format('%.1f %s %s', material:get('feedback'), material.shader == gather, material:support().state)
    )"), "0.9 true supported");
    // clang-format on
    fixture.frames(4);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(AntialiasingMaterial3DTest, AnswersWithClearSentencesForWhatItRefuses) {
    EXPECT_NE(fixture.lua("local ok, message = pcall(graphics3d.newAntialiasingMaterial, gather, {jitter = {m.vec2(0.75, 0)}}) return message").find("Each offset of the jitter of an antialiasing material is a share of a pixel and must be from -0.5 to 0.5 along each axis."), std::string::npos);
    EXPECT_NE(fixture.lua("local ok, message = pcall(graphics3d.newAntialiasingMaterial, gather, {glow = 1}) return message").find("The shader \"antialiasing-gather\" has no uniform named \"glow\"."), std::string::npos);
}

} // namespace haylen::lua::graphics3d
