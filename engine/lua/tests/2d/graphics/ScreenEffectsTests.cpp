#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics2d {

TEST(ScreenEffects2DTest, LuaReachesFlashDistortionPostProcessingAndSpriteEffects) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        graphics = require('haylen.graphics')
        graphics2d = require('haylen.graphics2d')
        camera = graphics2d.newCamera()
        camera:flash('#C0FFFFFF', 0.5)
        hero = graphics2d.newSprite(graphics.whiteTexture(), {x = 10, width = 32, height = 32, effect = {dissolve = 0.5, dissolveColor = '#FFFF8000', outlineWidth = 2}})
        lut = graphics.newTexture(16, 4)
        require('haylen.scene').push({render = function()
            graphics2d.beginWorld(camera, {postProcess = {distortion = 20, chromaticAberration = 3, pixelate = 4, blur = 6, bloomStrength = 0.6, bloomThreshold = 0.7, bloomRadius = 10, colorLut = lut, colorLutStrength = 0.5, grain = 0.2, dither = true}})
            lit = graphics2d.canvasLit()
            hero:draw()
            graphics2d.draw(graphics.whiteTexture(), 0, 0, {width = 40, height = 40, distortion = 0.8})
            graphics2d.draw(graphics.whiteTexture(), 0, 0, {effect = {glowSize = 6, glowColor = '#FFFFD040'}})
        end})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(lit) .. ' ' .. graphics2d.stats().sprites"), "false 4");
    EXPECT_EQ(fixture.lua("return camera:flashColor().a > 0 and camera:flashColor().a < 0.76"), "true");
    EXPECT_EQ(fixture.lua("local e = hero.effect return e.dissolve .. ' ' .. e.dissolveColor:toHex() .. ' ' .. e.outlineWidth .. ' ' .. e.glowSize"), "0.5 #FFFF8000 2.0 0.0");
    EXPECT_EQ(fixture.lua("hero.effect = {glowSize = 4} hero.distortion = 0.5 return hero.effect.glowSize .. ' ' .. hero.distortion"), "4.0 0.5");
    EXPECT_NE(fixture.lua("hero.effect = {dissolve = 3}").find("dissolve and a dissolve edge from 0 to 1"), std::string::npos);
    EXPECT_NE(fixture.lua("hero.effect = {melt = 1}").find("Unknown option \"melt\""), std::string::npos);
}

} // namespace haylen::lua::graphics2d
