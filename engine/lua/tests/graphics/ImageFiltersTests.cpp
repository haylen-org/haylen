#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics {

TEST(ImageFiltersTest, AppliesEffectsInPlaceAndOnTheTaskPool) {
    test::LuaFixture fixture;
    fixture.runLua("graphics = require('haylen.graphics') async = require('async') image = graphics.newImage(4, 4, '#FF0A141E')");
    EXPECT_EQ(fixture.lua("image:invert() return image:pixel(0, 0):toHex()"), "#FFF5EBE1");
    EXPECT_EQ(fixture.lua("image:adjust({saturation = 0}) image:blur(1) image:grayscale() image:tint('#FF000000', 0) image:pixelate(2) image:sharpen() image:outline('#FF000000', 1) return image.width"), "4");
    // clang-format off
    fixture.runLua(R"(
        async.spawn(function()
            local result = image:applyAsync({{effect = 'invert'}, {effect = 'pixelate', size = 2}}):await()
            done = result:pixel(0, 0):toHex() .. ' ' .. image:pixel(0, 0):toHex()
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return tostring(done)") != "nil"; }));
    EXPECT_EQ(fixture.lua("local inverted, original = done:match('(%S+) (%S+)') return tostring(inverted ~= original)"), "true");
    EXPECT_NE(fixture.lua("image:applyAsync({{effect = 'melt'}})").find("The option \"effect\" of \"applyAsync\" is invalid: unknown value 'melt'."), std::string::npos);
    EXPECT_NE(fixture.lua("image:applyAsync({{effect = 'blur', radius = 2, sigma = 1}})").find("Unknown option \"sigma\"."), std::string::npos);
    EXPECT_NE(fixture.lua("image:applyAsync({{effect = 'pixelate', size = 1e20}})").find("size"), std::string::npos);
    EXPECT_NE(fixture.lua("image:adjust({gamma = 2})").find("Unknown option \"gamma\"."), std::string::npos);
    EXPECT_NE(fixture.lua("image:blur(-1)").find("A blur has a radius from 0 to 64 pixels."), std::string::npos);
    EXPECT_NE(fixture.lua("image:adjust({contrast = 0 / 0})").find("An adjustment of the colors has a finite brightness, contrast, saturation and hue."), std::string::npos);
    EXPECT_NE(fixture.lua("image:grayscale(math.huge)").find("A grayscale has a finite amount."), std::string::npos);
    EXPECT_NE(fixture.lua("image:tint('#FF000000', 0 / 0)").find("A tint has a finite amount and a color of finite channels."), std::string::npos);
}

TEST(ImageFiltersTest, ComparesAnImageWithAReferenceAtOnceAndOnTheTaskPool) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        graphics = require('haylen.graphics') async = require('async')
        reference = graphics.newImage(8, 4, '#FF204060')
        image = reference:clone()
        image:setPixel(2, 1, '#FF20406A')
        image:setPixel(5, 3, '#FF204061')
        same = image:compare(reference, {tolerance = 10})
        result = image:compare(reference)
        async.spawn(function()
            local answer = image:compareAsync(reference, {share = 0.5}):await()
            done = tostring(answer.matches) .. ' ' .. answer.differing
        end)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return tostring(same.matches) .. ' ' .. same.differing .. ' ' .. same.largest .. ' ' .. tostring(same.area)"), "true 0 10 nil");
    EXPECT_EQ(fixture.lua("return tostring(result.matches) .. ' ' .. result.differing .. ' ' .. tostring(result.share == 1 / 32)"), "false 1 true");
    EXPECT_EQ(fixture.lua("local area = result.area return string.format('%d %d %d %d', area.x, area.y, area.width, area.height)"), "2 1 1 1");
    EXPECT_EQ(fixture.lua("local difference = image:difference(reference) return difference:pixel(2, 1):toHex() .. ' ' .. difference:pixel(0, 0):toHex()"), "#FF0A0A0A #FF000000");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return tostring(done)") != "nil"; }));
    EXPECT_EQ(fixture.lua("return done"), "true 1");

    EXPECT_NE(fixture.lua("image:compare(reference, {tolerance = 256})").find("The tolerance of a comparison of images needs a difference of a channel from 0 to 255 and a share of the pixels from 0 to 1."), std::string::npos);
    EXPECT_NE(fixture.lua("image:compare(reference, {blur = 1})").find("Unknown option \"blur\"."), std::string::npos);
    EXPECT_NE(fixture.lua("image:difference(graphics.newImage(4, 4, '#FF000000'))").find("An image of 8 by 4 pixels has no difference to show against a reference of 4 by 4. Give two images of the same size."), std::string::npos);
}

} // namespace haylen::lua::graphics
