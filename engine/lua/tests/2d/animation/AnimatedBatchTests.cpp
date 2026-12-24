#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

#include "haylen/2d/animation/SpriteAnimation2D.hpp"
#include "haylen/2d/graphics/AnimatedBatch2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::animation2d {

TEST(AnimatedBatch2DTest, PlaysCrowdsFromLua) {
    const std::vector<std::uint8_t> image = test::TestFiles::pngImage(64, 16, 0xFFFFFFFFU);
    test::LuaFixture fixture({{"content/units.png", std::string(image.begin(), image.end())}});
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        animation2d = require('haylen.animation2d')
        assets = require('haylen.assets')
        local sheet = assets.texture('units.png')
        local walk = animation2d.fromGrid(sheet, {frameWidth = 16, frameHeight = 16, framesPerSecond = 10})
        local die = animation2d.fromGrid(sheet, {frameWidth = 16, frameHeight = 16, cells = {3, 4}, framesPerSecond = 10, loop = 'once'})
        crowd = animation2d.newAnimatedBatch(sheet, {walk = walk, die = die})
        for index = 1, 20 do
            crowd:add({x = index * 20, y = 10, animation = index % 5 == 0 and 'die' or 'walk', speed = 1 + index % 2})
        end
        ended = {}
        crowd:on('complete', function(list) for _, index in ipairs(list) do ended[#ended + 1] = index end end, {owner = crowd})
        crowd:update(0.25)
        local sprite = crowd:get(2)
        return crowd:size() .. ' ' .. table.concat(ended, ',') .. ' ' .. sprite.animation .. ' ' .. sprite.frame .. ' ' .. sprite.source.x
    )"), "20 5,10,15,20 walk 3 32.0");
    // clang-format on
    EXPECT_EQ(fixture.lua("crowd:play(1, 'die', true) crowd:set(1, {speed = 2, scaleX = 2}) crowd:update(0.1) return crowd:animation(1) .. ' ' .. crowd:frame(1) .. ' ' .. crowd:get(1).width .. ' ' .. #crowd:finished()"), "die 2 32.0 1");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(crowd.add, crowd, {animation = 'fly'}) return message:match('The animation.*')"), "The animation \"fly\" does not exist in this animated batch.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(crowd.on, crowd, 'loop', function() end) return message:match('The .*')"), "The animated batch has no event \"loop\". Its only event is \"complete\".");
    EXPECT_EQ(fixture.lua("crowd:seek(3, 0.35) local sprite = crowd:get(3) return crowd:frame(3) .. ' ' .. string.format('%.2f', sprite.time) .. ' ' .. sprite.source.x"), "4 0.35 48.0");
    EXPECT_EQ(fixture.lua("crowd:addAnimation('idle', animation2d.fromGrid(assets.texture('units.png'), {frameWidth = 16, frameHeight = 16, cells = {2, 2}})) crowd:play(2, 'idle') return #crowd:animationNames() .. ' ' .. crowd:get(2).source.x"), "3 16.0");

    // A table that fails adds no sprite and changes none.
    EXPECT_EQ(fixture.lua("return tostring(pcall(crowd.add, crowd, {animation = 'walk', speed = 'fast'})) .. ' ' .. tostring(pcall(crowd.set, crowd, 3, {x = 5, animation = 'fly'})) .. ' ' .. crowd:size() .. ' ' .. crowd:get(3).x"), "false false 20 60.0");
    EXPECT_NE(fixture.lua("crowd:seek(99, 0)").find("sprite index out of range"), std::string::npos);

    // A list of sprites leaves in one call, the sprites after each one keep their places and animations, and a wrong list removes none.
    EXPECT_NE(fixture.lua("crowd:remove({3, 1, 3})").find("a sprite comes twice"), std::string::npos);
    EXPECT_EQ(fixture.lua("crowd:remove({20, 1, 5, 4}) return crowd:size() .. ' ' .. crowd:get(2).x .. ' ' .. crowd:get(3).x .. ' ' .. crowd:animation(7) .. ' ' .. crowd:get(16).x"), "16 60.0 120.0 die 380.0");
}

TEST(AnimatedBatch2DTest, AScriptPlaysTheCrowdOfAPlugin) {
    test::LuaFixture fixture;
    const haylen::graphics::Texture sheet = fixture.engine().getGraphics().createTexture(haylen::graphics::Image(32, 16));
    const auto crowd = std::make_shared<haylen::graphics2d::AnimatedBatch2D>(sheet);
    crowd->addAnimation("walk", haylen::animation2d::SpriteAnimation2D::fromGrid(sheet, {.frameSize = {16.0F, 16.0F}}));
    lua_State* state = fixture.lua();
    RegisteredObjects::push(state, {.type = fixture.engine().getTypes().get<haylen::graphics2d::AnimatedBatch2D>().getId(), .pointer = crowd.get()});
    lua_setglobal(state, "crowd");

    EXPECT_EQ(fixture.lua("crowd:add({x = 5}) crowd:update(0.15) return crowd:size() .. ' ' .. crowd:frame(1)"), "1 2");
    EXPECT_EQ(crowd->get(0).position.x, 5.0F);
}

} // namespace haylen::lua::animation2d
