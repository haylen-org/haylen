#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "support/LuaFixture.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::lua::graphics3d {

// Runs the post materials of 3D from Lua on the headless engine: their values, the settings that cameras give them in `camera.post`, and the sentences of what they refuse.
class PostMaterial3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            assets = require('haylen.assets')
            graphics = require('haylen.graphics')
            graphics3d = require('haylen.graphics3d')
            nodesWorld = require('haylen.nodes').newWorld()
            world = graphics3d.renderWorld(nodesWorld)
            world:add({mesh = graphics3d.newMesh(graphics3d.primitives.box()), materials = {graphics3d.newMaterial()}})
            camera = graphics3d.newCamera({position = m.vec3(0, 1, 4)})
        )");
        // clang-format on
        ASSERT_TRUE(fixture.readShaders3D());
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // The package holds the post materials of the test data.
    [[nodiscard]] static std::map<std::string, std::string> getFiles() {
        const std::vector<std::uint8_t>& scanlines = test::MaterialShaders::postScanlines();
        const std::vector<std::uint8_t> glow = test::MaterialShaders::read("post-glow");
        const std::vector<std::uint8_t> parameters = test::MaterialShaders::read("post-parameters");
        return {{"content/shaders/post-parameters.shader", std::string(parameters.begin(), parameters.end())}, {"content/shaders/post-scanlines.shader", std::string(scanlines.begin(), scanlines.end())}, {"content/shaders/post-glow.shader", std::string(glow.begin(), glow.end())}};
    }

    test::LuaFixture fixture{getFiles()};
};

TEST_F(PostMaterial3DTest, MakesAPostMaterialWithItsStageAndValues) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local scanlines = graphics3d.newPostMaterial(assets.shader('shaders/post-scanlines.shader'), {stage = 'output', strength = 0.25, tint = {r = 1, g = 0.5, b = 0, a = 1}})
        scanlines:set('pattern', graphics.newTexture(1, 1, {fill = '#FFFFFFFF'}))
        local tint = scanlines:get('tint')
        local plain = graphics3d.newPostMaterial(assets.shader('shaders/post-scanlines.shader'))
        return string.format('%s %g %g %g %s %s %g', scanlines.stage, scanlines:get('strength'), tint.r, tint.b, scanlines:get('pattern') and 'texture' or 'none', plain.stage, plain:get('strength'))
    )"), "output 0.25 1 0 texture display 0");
    // clang-format on
}

TEST_F(PostMaterial3DTest, DrawsItsPassesWithValuesThatTweensAnimate) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        glow = graphics3d.newPostMaterial(assets.shader('shaders/post-glow.shader'), {stage = 'lens', passes = {{features = {'bright'}, scale = 4}, {}}, threshold = 0.5})
        graphics3d.addPostEffect('glow', glow)
        camera.post = {effects = {'glow'}}
        require('haylen.scene').push({render = function() graphics3d.render(world, camera) end})
        glow.strength = 1
        require('haylen.tween').to(glow, 0.05, {strength = 3})
        return string.format('%g %g', glow.threshold, glow.strength)
    )"), "0.5 1");
    // clang-format on
    fixture.frames(10);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(lua("return string.format('%g', glow.strength)"), "3");
}

TEST_F(PostMaterial3DTest, TakesTheValuesThatEachCameraGivesIt) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local scanlines = graphics3d.newPostMaterial(assets.shader('shaders/post-scanlines.shader'), {strength = 0.25, tint = '#FFFFFFFF'})
        graphics3d.addPostEffect('scanlines', scanlines)
        camera.post = {effects = {'scanlines'}, scanlines = {strength = 0.5}}
        require('haylen.scene').push({render = function() graphics3d.render(world, camera) end})
        local settings = camera.post.scanlines
        return string.format('%g %g %g %s', settings.strength, settings.tint.a, scanlines:get('strength'), tostring(settings.pattern))
    )"), "0.5 1 0.25 nil");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(PostMaterial3DTest, ReadsTheParametersOfTheSceneAndOfItsCamera) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local wash = graphics3d.newPostMaterial(assets.shader('shaders/post-parameters.shader'), {stage = 'scene', share = 1})
        graphics3d.addPostEffect('washed', wash)
        camera.post = {effects = {'washed'}}
        graphics3d.setParameters('weather', {wash = '#FF8080FF'})
        camera:updateParameters('lens', {lens = {1, 1, 0.5, 1}})
        require('haylen.scene').push({render = function() graphics3d.render(world, camera) end})
        local refused, message = pcall(wash.set, wash, 'wash', '#FFFFFFFF')
        return string.format('%s %s', refused, message:match('The uniform.*'))
    )"), "false The uniform \"wash\" of the shader \"post-parameters\" reads the parameters \"weather\" of the scene, which every material shares. Set it with \"graphics3d.setParameters\".");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(PostMaterial3DTest, AnswersWithClearSentencesForWhatItRefuses) {
    const std::string shader = "assets.shader('shaders/post-scanlines.shader')";
    const std::string glow = "assets.shader('shaders/post-glow.shader')";
    EXPECT_NE(lua("local ok, message = pcall(graphics3d.newPostMaterial, " + glow + ", {passes = {{features = {'bright'}, size = 2}, {}}}) return message").find("Unknown option \"size\"."), std::string::npos);
    EXPECT_NE(lua("local ok, message = pcall(graphics3d.newPostMaterial, " + glow + ", {passes = {{features = {'bright'}, scale = 2}}}) return message").find("The last pass of a post material draws the image of the view, so its scale must be 1."), std::string::npos);
    EXPECT_NE(lua("local scanlines = graphics3d.newPostMaterial(" + shader + ") local ok, message = pcall(function() scanlines.glow = 1 end) return message").find("The shader \"post-scanlines\" has no uniform named \"glow\"."), std::string::npos);
    EXPECT_NE(lua("local ok, message = pcall(graphics3d.newPostMaterial, " + shader + ", {stage = 'sideways'}) return message").find("sideways"), std::string::npos);
    EXPECT_NE(lua("local ok, message = pcall(graphics3d.newPostMaterial, " + shader + ", {glow = 1}) return message").find("The shader \"post-scanlines\" has no uniform named \"glow\"."), std::string::npos);
    EXPECT_NE(lua("local scanlines = graphics3d.newPostMaterial(" + shader + ") local ok, message = pcall(scanlines.set, scanlines, 'strength', 0 / 0) return message").find("The uniform \"strength\" takes finite numbers."), std::string::npos);
    // clang-format off
    EXPECT_NE(lua(R"(
        graphics3d.addPostEffect('lines', graphics3d.newPostMaterial(assets.shader('shaders/post-scanlines.shader')))
        local ok, message = pcall(function() camera.post = {effects = {'lines'}, lines = {glow = 1}} end)
        return message
    )").find("has no uniform named \"glow\"."), std::string::npos);
    // clang-format on
}

} // namespace haylen::lua::graphics3d
