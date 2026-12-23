#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Makes the stylized effects of 3D views from Lua on the headless engine, with their options as properties, their checks and the settings that a camera gives them.
class StyleEffects3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("m = require('haylen.math') graphics = require('haylen.graphics') graphics3d = require('haylen.graphics3d')");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

// Every effect takes a value of each of its options, reads it back as a property, takes another one there and joins a camera with it as a setting.
TEST_F(StyleEffects3DTest, KeepsEveryOptionOfEveryEffect) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local glyphs = graphics.newTexture(16, 2, {fill = '#FFFFFFFF'})
        local red, blue = m.color(1, 0, 0, 1), m.color(0, 0, 1, 0.5)
        local effects = {
            {'newEdgeLines', {color = red, width = 2, depth = 0.25, normal = 0.5, brightness = 0.125, instances = false, background = blue, maxDistance = 8}},
            {'newPixelation', {size = 8, depthEdge = 0.25, normalEdge = 0.5}},
            {'newPosterize', {levels = 4, dither = 'noise', size = 2, strength = 0.5}},
            {'newHalftone', {mode = 'dots', size = 4, angle = 0.5, ink = red, paper = blue, strength = 0.5}},
            {'newGlitch', {strength = 0.25, rate = 4, bandHeight = 16, slip = 0.5}},
            {'newColorLook', {look = 'twoStrip', strength = 0.5, color = red, fade = blue}},
            {'newMirror', {mode = 'kaleidoscope', wedges = 8, angle = 0.5, center = m.vec2(0.25, 0.75)}},
            {'newAscii', {size = 16, colored = false, ink = red, paper = blue, strength = 0.5, glyphs = glyphs, glyphCount = 8}},
            {'newCrt', {scanlines = 0.25, lineHeight = 4, mask = 0.5, maskWidth = 6, curvature = 0.125, corners = 0.25}},
            {'newBlur', {mode = 'bilateral', radius = 12, tolerance = 0.5}},
            {'newAfterimage', {persistence = 0.5}},
        }
        local wrong = {}
        local function same(read, given)
            if type(given) == 'table' or type(given) == 'userdata' then
                return given == glyphs and read ~= nil or read.r ~= nil and read.r == given.r and read.a == given.a or read.x ~= nil and read.x == given.x and read.y == given.y
            end
            return read == given
        end
        for _, entry in ipairs(effects) do
            local name, options = entry[1], entry[2]
            local effect, plain = graphics3d[name](options), graphics3d[name]()
            local connection = graphics3d.addPostEffect(name, plain)
            local camera = graphics3d.newCamera({post = {effects = {name}, [name] = options}})
            for key, given in pairs(options) do
                plain[key] = given
                if not (same(effect[key], given) and same(plain[key], given) and same(camera.post[name][key], given)) then
                    wrong[#wrong + 1] = name .. '.' .. key
                end
            end
            connection:disconnect()
        end
        return table.concat(wrong, ' ')
    )"), "");
    // clang-format on
}

// A value that an effect cannot draw with raises the sentence that says what it takes and leaves the effect as it was.
TEST_F(StyleEffects3DTest, AnswersWithClearSentencesForWrongOptions) {
    EXPECT_NE(lua("graphics3d.newPixelation({size = 0})").find("The size of the cells of a pixelation must be from 1 to 64 points."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newHalftone({cells = 4})").find("Unknown option \"cells\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMirror({mode = 'corner'})").find("corner"), std::string::npos);
    EXPECT_NE(lua("graphics3d.newCamera({post = {effects = {'posterize'}, posterize = {levels = 1}}})").find("The levels of a posterization must be from 2 to 256."), std::string::npos);

    fixture.runLua("blur = graphics3d.newBlur({radius = 4})");
    EXPECT_NE(lua("blur.radius = 65").find("The radius of a blur must be from 0 to 64 points."), std::string::npos);
    EXPECT_EQ(lua("return string.format('%g', blur.radius)"), "4");
}

} // namespace haylen::lua::graphics3d
