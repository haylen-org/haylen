#include <gtest/gtest.h>

#include <cstddef>
#include <string>

#include "haylen/core/Engine.hpp"
#include "support/AllocationTracker.hpp"
#include "support/LuaFixture.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::lua::graphics2d {

// Uniforms that Lua sets every frame, lists of numbers among them, and the draws that take the material allocate nothing once their storage has grown.
TEST(Material2DTest, SetsUniformsEveryFrameWithoutAllocating) {
    const std::string compiled(test::MaterialShaders::tint().begin(), test::MaterialShaders::tint().end());
    test::LuaFixture fixture({{"content/shaders/tint.shader", compiled}});
    // clang-format off
    fixture.runLua(R"(
        graphics = require('haylen.graphics') graphics2d = require('haylen.graphics2d') scene = require('haylen.scene') m = require('haylen.math')
        tint = graphics2d.newMaterial(require('haylen.assets').shader('shaders/tint.shader'))
    )");
    // clang-format on
    // clang-format off
    const auto measure = [&fixture](const std::string& body) {
        fixture.runLua("scene.clear() scene.push({render = function() graphics2d.beginScreen() " + body + " end})");
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    // clang-format on
    const std::size_t empty = measure("");
    EXPECT_EQ(measure("tint:set('strength', 0.5) tint:set('palette', {1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 1}) tint:set('tint', '#FF8040FF') tint:set('offset', m.vec2(1, 2)) graphics2d.draw(graphics.whiteTexture(), 0, 0, {width = 10, height = 10, material = tint})"), empty);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(Material2DTest, LoadsShadersAndDrawsWithMaterials) {
    const std::string compiled(test::MaterialShaders::tint().begin(), test::MaterialShaders::tint().end());
    test::LuaFixture fixture({{"content/shaders/tint.shader", compiled}});
    // clang-format off
    fixture.runLua(R"(
        assets = require('haylen.assets')
        graphics = require('haylen.graphics')
        graphics2d = require('haylen.graphics2d')
        m = require('haylen.math')
        shader = assets.shader('shaders/tint.shader')
        tint = graphics2d.newMaterial(shader, {tint = '#FF8040FF', strength = 0.5, offset = {1, 2}, steps = 1, transform = m.transform2d(), glow = {r = 1, g = 0.5, b = 0}, palette = {1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 1}, mask_texture = graphics.whiteTexture()})
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return shader.name .. ' ' .. #shader.uniforms .. ' ' .. shader.uniforms[1].name .. ' ' .. shader.uniforms[1].type .. ' ' .. shader.uniforms[5].count .. ' ' .. shader.textures[1] .. ' ' .. #shader.storageBuffers"), "tint 8 tint vec4 3 mask_texture 0");
    EXPECT_EQ(fixture.lua("return tostring(assets.load('shaders/tint.shader') == shader) .. ' ' .. tostring(tint.shader == shader)"), "true true");
    EXPECT_EQ(fixture.lua("local read = {} for _, name in ipairs(shader.readUniforms) do read[name] = true end return tostring(read.tint and read.palette and read.weights and read.steps)"), "true");
    EXPECT_EQ(fixture.lua("local p = shader.properties return #p .. ' ' .. p[1].name .. ' ' .. tostring(p[1].color) .. ' ' .. p[1].group .. ' ' .. tostring(p[1].range)"), "4 tint true Tint look nil");
    EXPECT_EQ(fixture.lua("local p = shader.properties[2] return p.name .. ' ' .. p.range.minimum .. ' ' .. p.range.maximum .. ' ' .. p.unit .. ' ' .. tostring(p.color)"), "strength 0.0 2.5 x false");
    EXPECT_EQ(fixture.lua("local p = shader.properties return table.concat(p[3].options, ',') .. ' ' .. tostring(p[3].group) .. ' ' .. p[4].name .. ' ' .. p[4].group"), "one,two,three nil mask_texture Masks");
    EXPECT_EQ(fixture.lua("return tint:get('strength') .. ' ' .. tint:get('offset').y .. ' ' .. tint:get('steps') .. ' ' .. string.format('%.2f', tint:get('tint').g) .. ' ' .. tint:get('glow').y .. ' ' .. #tint:get('palette') .. ' ' .. tint:get('mask_texture').width"), "0.5 2.0 1 0.25 0.5 12 1");
    EXPECT_EQ(fixture.lua("tint:set('offset', m.vec2(5, 6)) tint:set('tint', {1, 1, 1, 0.5}) tint:set('mask_texture', nil) return tint:get('offset').x .. ' ' .. tint:get('tint').a .. ' ' .. tostring(tint:get('mask_texture'))"), "5.0 0.5 nil");

    EXPECT_EQ(fixture.lua("tint:set('glow', m.vec3(1, 2, 3)) tint:set('tint', m.vec4(0, 0.25, 0.5, 1)) tint:set('steps', 1.6) return tint:get('glow').z .. ' ' .. tint:get('tint').b .. ' ' .. tint:get('steps')"), "3.0 0.5 2");
    EXPECT_EQ(fixture.lua("tint:set('glow', {x = 4, y = 5, z = 6}) tint:set('offset', {x = 7, y = 8}) return tint:get('glow').z .. ' ' .. tint:get('offset').y"), "6.0 8.0");

    // clang-format off
    fixture.runLua(R"(
        require('haylen.scene').push({render = function()
            local camera = graphics2d.newCamera()
            graphics2d.beginWorld(camera, {ambientLight = '#FF808080', postProcess = {materials = {tint}}})
            graphics2d.draw(graphics.whiteTexture(), 0, 0, {width = 10, height = 10, material = tint})
            local sprite = graphics2d.newSprite(graphics.whiteTexture(), {material = tint})
            sprite:draw()
            spriteMaterial = sprite.material
            graphics2d.drawText(nil, 'Hi', 0, 0, {material = tint})
        end})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(spriteMaterial == tint) .. ' ' .. graphics2d.stats().canvases"), "true 1");

    // The gradient text program has no material form, so a text with both is an error.
    fixture.runLua("require('haylen.scene').replace({render = function() graphics2d.beginScreen() gradientError = select(2, pcall(graphics2d.drawText, nil, 'Hi', 0, 0, {material = tint, gradient = {colors = {'#FFFFFFFF'}}})) end})");
    fixture.frames(2);
    EXPECT_NE(fixture.lua("return gradientError").find("A text with a gradient does not take a material."), std::string::npos);

    EXPECT_NE(fixture.lua("graphics2d.newMaterial(shader, {missing = 1})").find("has no uniform named \"missing\""), std::string::npos);
    EXPECT_NE(fixture.lua("tint:set('tint', 1)").find("takes 4 numbers, not 1"), std::string::npos);
    EXPECT_NE(fixture.lua("tint:get('nothing')").find("has no uniform named \"nothing\""), std::string::npos);
    EXPECT_NE(fixture.lua("graphics2d.newMaterial(shader, {[1] = 2})").find("uniform names must be strings"), std::string::npos);
    EXPECT_NE(fixture.lua("assets.shader('shaders/missing.shader')").find("error: "), std::string::npos);
}

} // namespace haylen::lua::graphics2d
