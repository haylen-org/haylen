#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "support/GiveUpCheck.hpp"
#include "support/LuaFixture.hpp"
#include "support/SpriteAtlasFiles.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::animation2d {

TEST(Animation2DTest, AnimatesSpritesFromLua) {
    const std::vector<std::uint8_t> image = test::TestFiles::pngImage(64, 32, 0xFFFFFFFFU);
    test::LuaFixture fixture({{"content/ui/hero.json", test::SpriteAtlasFiles::kTaggedAtlas}, {"content/ui/hero.png", std::string(image.begin(), image.end())}, {"content/units/warrior.png", std::string(image.begin(), image.end())}});
    // clang-format off
    fixture.runLua(R"(
        animation2d = require('haylen.animation2d')
        graphics2d = require('haylen.graphics2d')
        assets = require('haylen.assets')
        sheet = assets.texture('units/warrior.png')
        run = animation2d.fromGrid(sheet, {frameWidth = 16, frameHeight = 16, framesPerSecond = 10})
        slash = animation2d.fromGrid(sheet, {frameWidth = 16, frameHeight = 16, cells = {2, 3}, framesPerSecond = 5, loop = 'once', margin = {0, 0}, spacing = {0, 0}})
        animator = animation2d.newSpriteAnimator(graphics2d.newSprite(sheet))
        animator:add('run', run)
        animator:add('slash', slash)
        events = {}
        frameListener = animator:on('frame', function(event) events[#events + 1] = event.name .. event.frame end)
        completeListener = animator:on('complete', function(event) events[#events + 1] = event.name .. ' done' animator:play('run') end)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return run.frameCount .. ' ' .. string.format('%.2f', run.duration) .. ' ' .. run.loop .. ' ' .. tostring(run.texture == sheet)"), "8 0.80 loop true");
    EXPECT_EQ(fixture.lua("local r = slash:frame(1) return r.x .. ' ' .. slash:frameAt(1)"), "16.0 2");
    EXPECT_EQ(fixture.lua("animator:play('slash') animator:update(0.25) animator:update(0.3) return table.concat(events, ',')"), "slash2,slash done");
    EXPECT_EQ(fixture.lua("return animator.current .. ' ' .. animator.frame .. ' ' .. tostring(animator.playing) .. ' ' .. tostring(animator.finished) .. ' ' .. animator.time"), "run 1 true false 0.0");
    EXPECT_EQ(fixture.lua("animator.speed = 2 animator.pivotY = 1 animator:update(0.1) return animator.sprite.source.x .. ' ' .. animator.sprite.pivotY"), "32.0 1.0");
    EXPECT_EQ(fixture.lua("return tostring(frameListener.connected) .. ' ' .. tostring(animator:has('run'))"), "true true");
    EXPECT_EQ(fixture.lua("frameListener:disconnect() animator.paused = true return tostring(frameListener.connected) .. ' ' .. tostring(animator.playing)"), "false false");
    EXPECT_EQ(fixture.lua("return animation2d.newSpriteAnimator(graphics2d.newSprite(sheet)).current"), "nil");
    EXPECT_EQ(fixture.lua("completeListener:disconnect() animator.speed = 1 animator.paused = false animator:play('slash') animator:queue('run') local before = animator.queuedCount animator:update(0.5) return before .. ' ' .. animator.queuedCount .. ' ' .. animator.current"), "1 0 run");
    EXPECT_EQ(fixture.lua("animator:queue('slash') animator:clearQueue() return animator.queuedCount"), "0");
    EXPECT_EQ(fixture.lua("animator:play('slash', true) animator:update(5) animator:queue('slash') return animator.frame .. ' ' .. tostring(animator.finished) .. ' ' .. tostring(animator.playing)"), "1 false true");
    EXPECT_EQ(fixture.lua("local a = animator:animation('slash') return a.frameCount .. ' ' .. a.loop .. ' ' .. string.format('%.2f %.2f', run.cycleDuration, animation2d.fromGrid(sheet, {frameWidth = 16, frameHeight = 16, loop = 'pingPong'}).cycleDuration)"), "2 once 0.80 1.40");
    EXPECT_NE(fixture.lua("animator:animation('fly')").find("The animation \"fly\" does not exist in this animator."), std::string::npos);

    fixture.runLua("atlas = assets.load('ui/hero.json', 'spriteAtlas2d')");
    EXPECT_EQ(fixture.lua("return #atlas:frameNames() .. ' ' .. table.concat(atlas:animationNames(), ',') .. ' ' .. table.concat(atlas:sliceNames(), ',')"), "4 back,bounce,hit,walk panel");
    EXPECT_EQ(fixture.lua("return atlas:animation('walk').frameCount .. ' ' .. atlas:source('hero 1').x .. ' ' .. tostring(atlas.texture == assets.texture('ui/hero.png'))"), "3 8.0 true");
    EXPECT_EQ(fixture.lua("return tostring(atlas == assets.load('ui/hero.json', 'spriteAtlas2d')) .. ' ' .. tostring(atlas == assets.load('ui/hero.json', 'spriteAtlas2d', {filter = 'nearest'})) .. ' ' .. tostring(atlas == atlas.texture)"), "true false false");
    EXPECT_EQ(fixture.lua("local s = graphics2d.newSprite(atlas.texture) atlas:apply(s, 'hero 0') return s.width .. ' ' .. s.pivotX"), "8.0 0.5");
    EXPECT_EQ(fixture.lua("return atlas:animationFromFrames({'hero 1', 'hero 2'}, {framesPerSecond = 2, loop = 'pingPong'}).duration"), "1.0");
    EXPECT_EQ(fixture.lua("return type(atlas:slice('panel'))"), "userdata");
    EXPECT_EQ(fixture.lua("return tostring(atlas:hasFrame('hero 0')) .. tostring(atlas:hasFrame('nope')) .. tostring(atlas:hasAnimation('walk')) .. tostring(atlas:hasAnimation('fly')) .. tostring(atlas:hasSlice('panel')) .. tostring(atlas:hasSlice('marker'))"), "truefalsetruefalsetruefalse");
    EXPECT_EQ(fixture.lua("local f = atlas:frame('hero 0') return f.source.width .. ' ' .. f.offset.x .. ' ' .. f.originalSize.x .. ' ' .. string.format('%.2f %.2f', f.duration, atlas:frame('hero 1').duration)"), "8.0 4.0 16.0 0.10 0.20");
    EXPECT_EQ(fixture.lua("return animation2d.fromFrames(sheet, {{0, 0, 8, 8}, {8, 0, 8, 8}}, {framesPerSecond = 4}).duration"), "0.5");

    // An atlas joins a builder with its frames and animations under a prefix, cut from the pixels of its texture.
    EXPECT_EQ(fixture.lua("local builder = animation2d.newAtlasBuilder() builder:addAtlas('knight/', atlas, assets.load('ui/hero.png', 'image')) local merged = builder:build() return builder.size .. ' ' .. table.concat(merged:animationNames(), ',') .. ' ' .. tostring(merged:hasFrame('knight/hero 0')) .. ' ' .. merged:animation('knight/walk').frameCount"), "4 knight/back,knight/bounce,knight/hit,knight/walk true 3");
    EXPECT_NE(fixture.lua("animation2d.newAtlasBuilder():addAtlas('knight/', atlas, require('haylen.graphics').newImage(2, 2))").find("The image of an atlas added to an atlas builder has the size of the texture of the atlas."), std::string::npos);

    EXPECT_NE(fixture.lua("return animation2d.fromGrid(sheet, {frameWidth = 16, frameHeight = 16, speed = 2})").find("Unknown option \"speed\""), std::string::npos);
    EXPECT_NE(fixture.lua("return animation2d.fromGrid(sheet, {frameWidth = 16, frameHeight = 16, framesPerSecond = 0})").find("framesPerSecond must be positive"), std::string::npos);
    EXPECT_NE(fixture.lua("return animation2d.fromFrames(sheet, {})").find("expected at least one frame"), std::string::npos);
    EXPECT_NE(fixture.lua("return run:frame(9)").find("frame index out of range"), std::string::npos);
    EXPECT_NE(fixture.lua("animator:play('fly')").find("The animation \"fly\" does not exist in this animator."), std::string::npos);
    EXPECT_NE(fixture.lua("animator:on('finish', function() end)").find("The sprite animator has no event \"finish\". Its events are \"frame\", \"event\" and \"complete\"."), std::string::npos);
    EXPECT_NE(fixture.lua("return atlas:source('nope')").find("The frame \"nope\" does not exist in this atlas."), std::string::npos);

    fixture.runLua("animator:play('slash', true) animator:on('complete', function() error('finish failed') end)");
    EXPECT_NE(fixture.lua("animator:update(5)").find("finish failed"), std::string::npos);
}

TEST(Animation2DTest, SeeksTheCurrentAnimationWithoutCallbacks) {
    const std::vector<std::uint8_t> image = test::TestFiles::pngImage(64, 32, 0xFFFFFFFFU);
    test::LuaFixture fixture({{"content/units/warrior.png", std::string(image.begin(), image.end())}});
    // clang-format off
    fixture.runLua(R"(
        animation2d = require('haylen.animation2d')
        graphics2d = require('haylen.graphics2d')
        sheet = require('haylen.assets').texture('units/warrior.png')
        animator = animation2d.newSpriteAnimator(graphics2d.newSprite(sheet))
        animator:add('run', animation2d.fromGrid(sheet, {frameWidth = 16, frameHeight = 16, framesPerSecond = 10}))
        reports = 0
        animator:on('frame', function() reports = reports + 1 end)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("animator.time = 0.5 return tostring(animator.current) .. ' ' .. animator.time"), "nil 0.0");
    EXPECT_EQ(fixture.lua("animator:play('run') animator.time = 0.35 return animator.frame .. ' ' .. string.format('%.2f', animator.time) .. ' ' .. animator.sprite.source.x .. ' ' .. reports"), "4 0.35 48.0 0");
    EXPECT_EQ(fixture.lua("animator.time = 0.65 return animator.frame .. ' ' .. reports"), "7 0");
    EXPECT_NE(fixture.lua("animator.time = 'soon'").find("number expected"), std::string::npos);
}

// A builder traces the outlines of the frames that save fill, which every sprite of the frame draws until a script gives it another source.
TEST(Animation2DTest, TracesTheOutlinesOfTheFramesOfABuiltAtlas) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        animation2d, graphics, graphics2d = require('haylen.animation2d'), require('haylen.graphics'), require('haylen.graphics2d')
        diamond = graphics.newImage(32, 32)
        for row = 0, 31 do
            local half = row < 16 and row + 1 or 32 - row
            diamond:fill('#FFFFFFFF', {16 - half, row, half * 2, 1})
        end
        builder = animation2d.newAtlasBuilder()
        builder:add('diamond', diamond)
        builder:add('square', graphics.newImage(16, 16, '#FFFFFFFF'))
        atlas = builder:build({outlineCorners = 8})
        sprite = graphics2d.newSprite(atlas.texture)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return #atlas:frame('diamond').outline .. ' ' .. tostring(atlas:frame('square').outline) .. ' ' .. tostring(builder:build():frame('diamond').outline)"), "8 nil nil");
    EXPECT_EQ(fixture.lua("atlas:apply(sprite, 'diamond') local corner = sprite.outline[1] return #sprite.outline .. ' ' .. tostring(corner.x >= 0 and corner.x <= 1 and corner.y >= 0 and corner.y <= 1)"), "8 true");
    EXPECT_EQ(fixture.lua("sprite.source = sprite.source return tostring(sprite.outline)"), "nil");
    EXPECT_EQ(fixture.lua("atlas:apply(sprite, 'diamond') sprite.texture = sprite.texture return tostring(sprite.outline)"), "nil");
    EXPECT_NE(fixture.lua("builder:build({outlineCorners = 9})").find("The outlines of the frames of an atlas have from 3 to 8 corners, or 0 for none, while it was given 9."), std::string::npos);
}

// The build of an atlas on the task pool gives its call up when the owner ends or the cancellation is cancelled first, and the app goes on.
TEST(Animation2DTest, GivesUpTheBuildOfAnAtlasWhenTheOwnerOrTheCancellationEndsFirst) {
    test::LuaFixture fixture;
    test::GiveUpCheck check(fixture);
    // clang-format off
    fixture.runLua(R"(
        animation2d, graphics = require('haylen.animation2d'), require('haylen.graphics')
        builder = animation2d.newAtlasBuilder()
        builder:add('tile', graphics.newImage(16, 16, '#FF336699'))
        giveUp('builder:buildAsync', 'owner', builder:buildAsync({padding = 2, owner = owner}))
        giveUp('builder:buildAsync', 'cancel', builder:buildAsync({padding = 2, cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on

    EXPECT_EQ(check.settle(), "");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("builder:buildAsync({owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
}

} // namespace haylen::lua::animation2d
