#include <gtest/gtest.h>
#include <lua.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "haylen/2d/animation/SpriteAnimator2D.hpp"
#include "haylen/2d/animation/SpriteAtlas2D.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "support/LuaFixture.hpp"
#include "support/SpriteAtlasFiles.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::animation2d {

class FrameData2DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static haylen::animation2d::SpriteAtlas2D parseAtlas(test::LuaFixture& fixture) {
        return haylen::animation2d::SpriteAtlas2D::parse(nlohmann::ordered_json::parse(test::SpriteAtlasFiles::kPunchAtlas), fixture.engine().getGraphics().createTexture(haylen::graphics::Image(128, 32)));
    }
};

TEST_F(FrameData2DTest, ExposesFrameDataToLua) {
    const std::vector<std::uint8_t> image = test::TestFiles::pngImage(128, 32, 0xFFFFFFFFU);
    test::LuaFixture fixture({{"content/fighter.json", test::SpriteAtlasFiles::kPunchAtlas}, {"content/fighter.png", std::string(image.begin(), image.end())}});
    // clang-format off
    fixture.runLua(R"(
        animation2d = require('haylen.animation2d')
        assets = require('haylen.assets')
        graphics2d = require('haylen.graphics2d')
        sheet = assets.texture('fighter.png')
        punch = animation2d.fromFrames(sheet, {
            {source = {0, 0, 32, 32}, pivot = {16, 30}, ticks = 2},
            {source = {32, 0, 32, 32}, pivot = {14, 30}, ticks = 3, events = {'swing'}, boxes = {{name = 'hit', x = 20, y = 8, width = 10, height = 6}}, points = {{name = 'hand', x = 24, y = 12}}},
            {source = {64, 0, 32, 32}, ticks = 1},
        }, {loop = 'once'})
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return punch:frameData(2).boxes[1].width .. ' ' .. punch:frameData(2).events[1] .. ' ' .. punch:frameData(1).pivot.x .. ' ' .. tostring(punch.countsTicks)"), "10.0 swing 16.0 true");

    // The data of a trimmed frame builds the same frame again.
    EXPECT_EQ(fixture.lua("local frame = animation2d.fromFrames(sheet, {animation2d.fromFrames(sheet, {{source = {8, 0, 24, 32}, offset = {8, 0}, originalSize = {32, 32}}}):frameData(1)}):frameData(1) return frame.offset.x .. ' ' .. frame.originalSize.x .. ' ' .. frame.source.width"), "8.0 32.0 24.0");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(animation2d.fromFrames, sheet, {{source = {0, 0, 8, 8}, ticks = 2}, {0, 0, 8, 8}}) return message:match('Every.*')"), "Every frame of an animation counts ticks, or none does.");
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local heard = {}
        local sprite = graphics2d.newSprite(sheet, {x = 100, y = 200})
        local animator = animation2d.newSpriteAnimator(sprite)
        animator:add('punch', punch)
        animator:on('event', function(event) heard[#heard + 1] = event.name .. ':' .. event.frame end)
        animator:play('punch')
        animator:step(2)
        local box = animator:box('hit')
        local x, y = animator:point('hand')
        return table.concat(heard, ',') .. ' ' .. box.x .. ' ' .. x .. ' ' .. y .. ' ' .. tostring(animator:box('guard')) .. ' ' .. tostring(animator.sprite == sprite)
    )"), "swing:2 106.0 110.0 182.0 nil true");
    // clang-format on
    EXPECT_EQ(fixture.lua("local animator = animation2d.newSpriteAnimator(graphics2d.newSprite(sheet)) animator:add('punch', punch) animator:play('punch') local ok, message = pcall(animator.update, animator, 0.1) return message:match('The animation.*')"), "The animation \"punch\" counts ticks, so it advances with \"step\".");
    EXPECT_EQ(fixture.lua("local anim = animation2d.fromGrid(sheet, {frameWidth = 32, frameHeight = 32, ticksPerFrame = 4}) anim:addEvent(2, 'step') return anim:frameData(2).events[1] .. ' ' .. anim:frameData(1).ticks"), "step 4");
    EXPECT_EQ(fixture.lua("local atlas = assets.load('fighter.json', 'spriteAtlas2d') local frame = atlas:frame('punch 1') return frame.boxes[1].name .. ' ' .. frame.events[2] .. ' ' .. frame.pivot.y"), "hit whoosh 30.0");
    EXPECT_EQ(fixture.lua("local atlas = assets.load('fighter.json', 'spriteAtlas2d') local sprite = graphics2d.newSprite(sheet) sprite.flipHorizontal = true atlas:apply(sprite, 'punch 1') return string.format('%.4f %.4f', sprite.pivotX, sprite.pivotY)"), "0.6667 0.9375");
}

// A plugin that hands its sprite animator to a script keeps the sprite to itself, so the script plays the animator and finds its boxes around the origin.
TEST_F(FrameData2DTest, AScriptPlaysTheSpriteAnimatorOfAPlugin) {
    test::LuaFixture fixture;
    fixture.runLua("animation2d = require('haylen.animation2d')");
    const auto animator = std::make_shared<haylen::animation2d::SpriteAnimator2D>();
    animator->add("punch", parseAtlas(fixture).getAnimation("punch"));
    lua_State* state = fixture.lua();
    RegisteredObjects::push(state, {.type = fixture.engine().getTypes().get<haylen::animation2d::SpriteAnimator2D>().getId(), .pointer = animator.get()});
    lua_setglobal(state, "animator");

    EXPECT_EQ(fixture.lua("animator:play('punch') animator:update(0.15) local box = animator:box('hit') return tostring(animator.sprite) .. ' ' .. string.format('%.1f %.1f', box.x, box.y)"), "nil 4.0 -22.0");
    EXPECT_EQ(animator->getFrame(), 1U);
}

} // namespace haylen::lua::animation2d
