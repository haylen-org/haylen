#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics2d {

TEST(PartMask2DTest, RecolorsFromLua) {
    test::LuaFixture fixture;
    fixture.lua("graphics = require('haylen.graphics') graphics2d = require('haylen.graphics2d') base = graphics.newTexture(4, 4) mask = graphics.newTexture(4, 4)");
    fixture.lua("hero = graphics2d.newSprite(base, {partMask = mask, partColors = {red = '#FFC03030', yellow = '#FFE0C040'}})");
    EXPECT_EQ(fixture.lua("return tostring(hero.partMask == mask) .. ' ' .. hero.partColors.red:toHex() .. ' ' .. hero.partColors.green:toHex() .. ' ' .. hero.partColors.yellow:toHex()"), "true #FFC03030 #FFFFFFFF #FFE0C040");
    EXPECT_NE(fixture.lua("hero.partColors = {purple = '#FFFFFFFF'}").find("Unknown option \"purple\""), std::string::npos);

    fixture.lua("crowd = graphics2d.newSpriteBatch(base) crowd:add({x = 1}) crowd:add({x = 2, partColors = {blue = '#FF3030C0'}}) crowd:set(1, {partColors = {green = '#FF30C030'}})");
    EXPECT_EQ(fixture.lua("return crowd:get(1).partColors.green:toHex() .. ' ' .. crowd:get(2).partColors.blue:toHex() .. ' ' .. crowd:get(2).x"), "#FF30C030 #FF3030C0 2.0");
    EXPECT_NE(fixture.lua("crowd:add({x = 3, partColors = {purple = '#FFFFFFFF'}})").find("Unknown option \"purple\""), std::string::npos);
    EXPECT_EQ(fixture.lua("return crowd:size()"), "2");

    // clang-format off
    fixture.lua(R"(
        scene = require('haylen.scene')
        scene.push({render = function()
            graphics2d.beginScreen()
            hero:draw()
            graphics2d.draw(base, 10, 10, {partMask = mask, partColors = {red = '#FF000000'}})
            crowd:draw({partMask = mask})
            graphics2d.drawBatch(base, {{x = 1, partColors = {red = '#FF102030'}}, {x = 2}}, {partMask = mask})
        end})
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("local stats = graphics2d.stats() return stats.sprites .. ' ' .. stats.instances"), "6 12");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::graphics2d
